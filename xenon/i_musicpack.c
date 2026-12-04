// Strife 360: the Veteran Edition soundtrack, from a music pack beside the .xex, in place of the OPL's music.
//
// GOG's and Steam's Strife: Veteran Edition come with its soundtrack as Ogg Vorbis files (music\D_*.ogg) and a
// music pack config, strife-music.cfg, in Chocolate Doom's format: a line per song, "<SHA1 of the WAD's music lump> =
// <file>". Put both beside strife.xex and, with the soundtrack chosen in Options > 360 Settings, each song the game
// starts is looked up by its lump's SHA1; one in the pack is played from its .ogg, decoded by stb_vorbis
// (third_party/stb_vorbis.c, xenon/i_vorbis.c) on the sound mixer's thread and resampled to the mixer's 48 kHz. A song
// not in the pack, or no pack at all, plays on the OPL as before (xenon/i_sound.c chooses).
//
// The files are read into memory by a thread of their own, from startup, and kept there (47 MB for Veteran
// Edition's 23): on the console a read after the hard drive has been idle can take seconds, which held the game up
// for up to 2.4 s as each song started when 0.3 read it then. A song asked for before its file is in is read next,
// and starts as soon as it is, the game going on meanwhile. The soundtrack's songs loop whole, as they have no loop
// points.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <SDL3/SDL.h>

#include "doomtype.h"
#include "i_musicpack360.h"
#include "m_argv.h"
#include "m_misc.h"
#include "sha1.h"

#define STB_VORBIS_HEADER_ONLY
#define STB_VORBIS_NO_PUSHDATA_API
#include "stb_vorbis.c"

// The config's name, beside the .xex (game:\, the current folder).
#define PACK_CONFIG "strife-music.cfg"

// Chosen in Options > 360 Settings, kept in crispy-strife.cfg: 1 for the soundtrack, 0 for the OPL.
int music_pack_on = 1;

// A file of the pack: several songs can share one.
typedef enum
{
    FILE_NOT_READ,
    FILE_READ,
    FILE_FAILED,
} file_state_t;

typedef struct
{
    char *path;
    unsigned char *data;
    int length;
    file_state_t state;
} pack_file_t;

typedef struct
{
    char hash[41];
    int file;
} pack_song_t;

#define MAX_PACK_SONGS 128

static pack_song_t songs[MAX_PACK_SONGS];
static int num_songs = 0;
static pack_file_t files[MAX_PACK_SONGS];
static int num_files = 0;

// The loader thread's state, under files_lock: which file is read next if any song waits for one, and the request
// it's for. Each play or stop counts a new request, so a song that's still loading when another is asked for (or
// the music stops) isn't started late.
static SDL_Mutex *files_lock = NULL;
static int wanted_file = -1;
static boolean wanted_looping;
static unsigned int request = 0;

// The song playing, on the mixer's thread: the decoder over its file in memory, and the decoded frames waiting to
// be resampled. Changed only with the mixer locked (I_LockSoundMixer), after files_lock if both are taken.
#define DECODE_FRAMES 1024

static stb_vorbis *decoder = NULL;
static boolean looping;
static boolean paused;
static boolean finished;
// Music volume, 0 to 127, as I_SetMusicVolume has it.
static int volume = 100;

// The decoded frames, stereo, with the last frame of the block before at [0] so resampling can reach back to it.
static short decoded[(DECODE_FRAMES + 1) * 2];
static int decoded_frames;
// Where in decoded the next output frame is, in 16.16 frames, and how far each output frame moves it.
static uint32_t position;
static uint32_t step;

static char *Trim(char *s)
{
    char *end;

    while (*s == ' ' || *s == '\t')
    {
        s++;
    }

    end = s + strlen(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n'))
    {
        *--end = '\0';
    }

    return s;
}

static int FileIndex(const char *path)
{
    for (int i = 0; i < num_files; i++)
    {
        if (!strcasecmp(files[i].path, path))
        {
            return i;
        }
    }

    files[num_files].path = M_StringDuplicate(path);
    files[num_files].data = NULL;
    files[num_files].length = 0;
    files[num_files].state = FILE_NOT_READ;

    return num_files++;
}

// Reads a whole file; NULL if it can't.
static unsigned char *ReadWholeFile(const char *path, int *length)
{
    FILE *f = M_fopen(path, "rb");
    unsigned char *data;
    long size;

    if (f == NULL)
    {
        return NULL;
    }

    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);

    data = size > 0 ? malloc(size) : NULL;
    if (data == NULL || fread(data, 1, size, f) != (size_t) size)
    {
        free(data);
        fclose(f);
        return NULL;
    }

    fclose(f);
    *length = (int) size;
    return data;
}

// Decodes the next block, keeping the last frame of the one before at [0]. With the song at its end, loops it or
// finishes. On the mixer's thread, or with it locked.
static void DecodeMore(void)
{
    int got;

    decoded[0] = decoded[(decoded_frames - 1) * 2];
    decoded[1] = decoded[(decoded_frames - 1) * 2 + 1];

    got = stb_vorbis_get_samples_short_interleaved(decoder, 2, decoded + 2, DECODE_FRAMES * 2);

    if (got == 0 && looping)
    {
        stb_vorbis_seek_start(decoder);
        got = stb_vorbis_get_samples_short_interleaved(decoder, 2, decoded + 2, DECODE_FRAMES * 2);
    }

    if (got == 0)
    {
        finished = true;
        return;
    }

    position -= (uint32_t) (decoded_frames - 1) << 16;
    decoded_frames = got + 1;
}

// Stops the song playing; its file stays in memory. Called with the mixer locked.
static void ReleaseDecoder(void)
{
    if (decoder != NULL)
    {
        stb_vorbis_close(decoder);
        decoder = NULL;
    }

    finished = false;
}

// Starts a file that's in memory playing, if it's still the song asked for (for_request). Takes files_lock, then
// the mixer's; the decoder is opened before either, so the mixer isn't held up while it reads the file's headers.
static void StartFile(int file, boolean loop, unsigned int for_request)
{
    stb_vorbis *opened;
    stb_vorbis_info info;
    int error = 0;

    opened = stb_vorbis_open_memory(files[file].data, files[file].length, &error, NULL);
    if (opened == NULL)
    {
        printf("MP_PlaySong: %s isn't Ogg Vorbis the decoder can read (error %d)\n", files[file].path, error);
        return;
    }

    info = stb_vorbis_get_info(opened);

    SDL_LockMutex(files_lock);

    if (request != for_request)
    {
        SDL_UnlockMutex(files_lock);
        stb_vorbis_close(opened);
        return;
    }

    I_LockSoundMixer();
    ReleaseDecoder();
    decoder = opened;
    looping = loop;
    finished = false;
    step = (uint32_t) (((uint64_t) info.sample_rate << 16) / I_SoundMixRate());
    // A silent frame before the song's first, for the first resample to reach back to.
    decoded[0] = decoded[1] = 0;
    decoded_frames = 1;
    position = 1 << 16;
    DecodeMore();
    I_UnlockSoundMixer();

    SDL_UnlockMutex(files_lock);
}

// The loader thread: reads every file of the pack into memory, a song waiting for its file first, and starts that
// song as its file comes in. Ends once all are read.
static int SDLCALL Loader(void *unused)
{
    Uint64 started = SDL_GetTicks();
    int read = 0;

    (void) unused;

    for (;;)
    {
        int file = -1;
        int length = 0;
        unsigned char *data;

        SDL_LockMutex(files_lock);
        if (wanted_file >= 0 && files[wanted_file].state == FILE_NOT_READ)
        {
            file = wanted_file;
        }
        else
        {
            for (int i = 0; i < num_files; i++)
            {
                if (files[i].state == FILE_NOT_READ)
                {
                    file = i;
                    break;
                }
            }
        }
        SDL_UnlockMutex(files_lock);

        if (file < 0)
        {
            break;
        }

        // The file's read with no lock held: the game and the mixer go on meanwhile.
        data = ReadWholeFile(files[file].path, &length);

        SDL_LockMutex(files_lock);
        files[file].data = data;
        files[file].length = length;
        files[file].state = data != NULL ? FILE_READ : FILE_FAILED;
        if (data == NULL)
        {
            printf("MP_Loader: can't read %s\n", files[file].path);
        }
        else
        {
            read++;
        }

        const boolean start = data != NULL && wanted_file == file;
        const boolean loop = wanted_looping;
        const unsigned int for_request = request;

        if (wanted_file == file)
        {
            wanted_file = -1;
        }
        SDL_UnlockMutex(files_lock);

        if (start)
        {
            StartFile(file, loop, for_request);
        }
    }

    printf("MP_Loader: %d of %d files in memory after %u ms\n", read, num_files,
           (unsigned) (SDL_GetTicks() - started));

    return 0;
}

boolean MP_Init(void)
{
    FILE *f;
    char line[512];
    SDL_Thread *thread;

    num_songs = 0;
    num_files = 0;

    if (M_CheckParm("-nomusicpack") > 0)
    {
        return false;
    }

    f = M_fopen(PACK_CONFIG, "r");
    if (f == NULL)
    {
        printf("MP_Init: no %s beside the .xex, so the music is the OPL's\n", PACK_CONFIG);
        return false;
    }

    while (fgets(line, sizeof(line), f) != NULL && num_songs < MAX_PACK_SONGS)
    {
        char *hash = Trim(line);
        char *equals;
        char *file;

        if (*hash == '#' || *hash == '\0')
        {
            continue;
        }

        equals = strchr(hash, '=');
        if (equals == NULL)
        {
            continue;
        }

        *equals = '\0';
        hash = Trim(hash);
        file = Trim(equals + 1);

        if (strlen(hash) != 40 || *file == '\0')
        {
            continue;
        }

        M_StringCopy(songs[num_songs].hash, hash, sizeof(songs[num_songs].hash));
        songs[num_songs].file = FileIndex(file);
        num_songs++;
    }

    fclose(f);

    printf("MP_Init: %s, %d songs in %d files\n", PACK_CONFIG, num_songs, num_files);

    if (num_songs == 0)
    {
        return false;
    }

    files_lock = SDL_CreateMutex();
    if (files_lock == NULL)
    {
        printf("MP_Init: no mutex (%s), so the music is the OPL's\n", SDL_GetError());
        num_songs = 0;
        return false;
    }

    thread = SDL_CreateThread(Loader, "strife360 music loader", NULL);
    if (thread == NULL)
    {
        printf("MP_Init: no loader thread (%s), so the music is the OPL's\n", SDL_GetError());
        num_songs = 0;
        return false;
    }

    SDL_DetachThread(thread);

    return true;
}

boolean MP_Available(void)
{
    return num_songs > 0;
}

void *MP_RegisterSong(void *data, int len)
{
    sha1_context_t context;
    sha1_digest_t digest;
    char hash[41];

    if (!music_pack_on || num_songs == 0)
    {
        return NULL;
    }

    SHA1_Init(&context);
    SHA1_Update(&context, data, len);
    SHA1_Final(digest, &context);

    for (int i = 0; i < 20; i++)
    {
        M_snprintf(hash + i * 2, 3, "%02x", digest[i]);
    }

    for (int i = 0; i < num_songs; i++)
    {
        if (!strcasecmp(hash, songs[i].hash) && files[songs[i].file].state != FILE_FAILED)
        {
            return &songs[i];
        }
    }

    return NULL;
}

boolean MP_PlaySong(void *handle, boolean loop)
{
    const pack_song_t *song = handle;
    const int file = song->file;
    unsigned int for_request;
    boolean ready;

    SDL_LockMutex(files_lock);
    for_request = ++request;
    ready = files[file].state == FILE_READ;
    wanted_file = ready ? -1 : file;
    wanted_looping = loop;
    SDL_UnlockMutex(files_lock);

    I_LockSoundMixer();
    ReleaseDecoder();
    paused = false;
    I_UnlockSoundMixer();

    // In memory already, it starts now; if not, the loader starts it as soon as its file is in.
    if (ready)
    {
        StartFile(file, loop, for_request);
    }

    return true;
}

void MP_StopSong(void)
{
    if (files_lock != NULL)
    {
        SDL_LockMutex(files_lock);
        request++;
        wanted_file = -1;
        SDL_UnlockMutex(files_lock);
    }

    I_LockSoundMixer();
    ReleaseDecoder();
    I_UnlockSoundMixer();
}

boolean MP_IsPlaying(void)
{
    // A song waiting for its file counts as playing: it will start.
    return (decoder != NULL && !finished) || wanted_file >= 0;
}

void MP_SetPaused(boolean pause)
{
    I_LockSoundMixer();
    paused = pause;
    I_UnlockSoundMixer();
}

void MP_SetVolume(int vol)
{
    I_LockSoundMixer();
    volume = vol < 0 ? 0 : vol > 127 ? 127 : vol;
    I_UnlockSoundMixer();
}

// Adds the song into the mix, frames stereo frames, on the mixer's thread with its lock held (xenon/i_sound.c).
void MP_Mix(int32_t *mix, int frames)
{
    // The soundtrack is mastered louder than the game's sound effects; three quarters keeps them heard.
    const int32_t gain = volume * 3 / 4;

    if (decoder == NULL || paused || finished || gain == 0)
    {
        return;
    }

    for (int f = 0; f < frames; f++)
    {
        while ((int) (position >> 16) >= decoded_frames)
        {
            DecodeMore();
            if (finished)
            {
                return;
            }
        }

        const int index = (int) (position >> 16);
        const int32_t frac = (int32_t) (position & 0xffff);
        const short *b = decoded + index * 2;
        const short *a = b - 2;

        for (int c = 0; c < 2; c++)
        {
            const int32_t sample = a[c] + (((b[c] - a[c]) * frac) >> 16);

            mix[f * 2 + c] += (sample * gain) / 127;
        }

        position += step;
    }
}
