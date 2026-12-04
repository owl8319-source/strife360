// Strife 360: stb_vorbis, the Ogg Vorbis decoder the Veteran Edition soundtrack plays through (xenon/i_musicpack.c).
// It's Sean Barrett's single-file decoder, unchanged, in third_party/stb_vorbis.c (public domain, or MIT; its licence
// is at its end). Built here, once; i_musicpack.c includes only its declarations. The push API isn't used.

#define STB_VORBIS_NO_PUSHDATA_API

// Its own code builds with warnings; they're not this port's to fix.
#if defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wunused-value"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif

#include "stb_vorbis.c"
