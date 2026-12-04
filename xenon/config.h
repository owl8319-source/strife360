// Strife 360: the build settings Crispy Doom's CMake would normally generate from cmake/config.h.cin.

#ifndef STRIFE360_CONFIG_H
#define STRIFE360_CONFIG_H

#define PACKAGE_NAME "Crispy Doom"
#define PACKAGE_TARNAME "crispy-doom"
#define PACKAGE_VERSION "7.2"
// Strife 360's own version, shown on the title screen (strife/d_main.c); keep CMakeLists.txt's VERSION the same.
#define STRIFE360_VERSION "0.6.2"
#define PACKAGE_STRING "Strife 360 " STRIFE360_VERSION " (Crispy Doom 7.2)"
#define PROGRAM_PREFIX "crispy-"

// Strife 360: true-color rendering, as Crispy Doom's CRISPY_TRUECOLOR build option: Strife draws in 32-bit colour, its
// lighting fading smoothly (256 light levels, not COLORMAP's 32) and its translucency blended, not looked up. The
// palette's flashes (hurt, pickups, nukage) are drawn over the frame by the GPU (xenon/i_video.c). Options > 360
// Settings > True Color turns the smooth colours off again, Strife's own palette's 32 levels kept.
#define CRISPY_TRUECOLOR

// newlib has <dirent.h> and declares strcasecmp and strncasecmp in <strings.h>.
#define HAVE_DIRENT_H
#define HAVE_DECL_STRCASECMP 1
#define HAVE_DECL_STRNCASECMP 1

#endif
