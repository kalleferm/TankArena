/* Tank Arena SDL3 port.

   This header replaces Allegro 3 and the DOS specific parts of DJGPP with
   the small subset the game uses. The implementation is in src/port.
*/

#ifndef TA_ALLEGRO_H
#define TA_ALLEGRO_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdint.h>
#include <stdarg.h>
#include <math.h>
#include <ctype.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>

#ifndef PI
#define PI 3.14159265358979323846
#endif

/****************************** TYPES **************************************/

typedef struct
{ unsigned char r, g, b, filler;
} RGB;

typedef RGB PALETTE[256];

typedef struct BITMAP
{ int w, h;
  unsigned char *dat;
  unsigned char **line;
} BITMAP;

typedef struct FONT FONT;

typedef struct
{ void *dat;
  int type;
  int size;
  char name[32];
} DATAFILE;

typedef struct
{ int bits, freq, len;
  unsigned char *data;
} SAMPLE;

typedef struct MIDI MIDI;

#define GFX_AUTODETECT	0
#define GFX_VGA 	1
#define GFX_MODEX	2

#define FLI_OK		0
#define FLI_ERROR	-2

extern BITMAP *screen;
extern PALETTE black_palette;
extern int ta_sound_ok;

#define SCREEN_W	(screen->w)
#define SCREEN_H	(screen->h)

#define DECLARE_COLOR_DEPTH_LIST(x)
#define END_OF_FUNCTION(x)

/****************************** SYSTEM *************************************/

void allegro_init(void);
void allegro_exit(void);

int  ta_timer(void);			/* 100 Hz game timer */
void ta_idle(void);			/* give time away, handle events */
void ta_poll(void);			/* handle events, show screen */
void ta_present(void);
void ta_find_data(const char *argv0);

FILE *ta_fopen(const char *fn, const char *mode);
int ta_file_exists(const char *fn);
#define fopen			ta_fopen
#define __file_exists(fn)	ta_file_exists(fn)

#define stricmp 		strcasecmp
#define strnicmp		strncasecmp

/* Windows has strupr, but no random and srandom */

#ifdef _WIN32
long ta_random(void);
void ta_srandom(unsigned seed);
#define random()		ta_random()
#define srandom(x)		ta_srandom(x)
#else
char *strupr(char *s);
#endif

void rest(int ms);
void vsync(void);

/****************************** PHONE CONTROLLER ***************************/

void ta_phone_start(void);
void ta_phone_poll(void);
const char *ta_phone_address(void);
int ta_phone_stick(int player, int *x, int *y);
int ta_phone_aim(int player, int *x, int *y);

/****************************** ONLINE GAME ********************************/

int ta_online_host(const char *option);
void ta_online_unhost(void);
int ta_online_hosting(void);
const char *ta_online_address(void);
int ta_online_join(const char *option);

#define ONLINE_LEFT		0	/* what ta_online_join returns: left with ESC */
#define ONLINE_NO_CONNECTION	1
#define ONLINE_LOST		2

int ta_key_char(void);
void ta_online_poll(void);
int ta_online_connected(void);
const char *ta_online_status(void);
void ta_online_view(int slot, BITMAP *b, int w, int h, int x, int y);
int ta_online_start(int deathmatch);
void ta_online_stop(void);
void ta_online_screen(BITMAP *b, int w, int h);
void ta_online_sound(int slot, int sample, int vol, int pan, int freq);

/****************************** CONFIG *************************************/

void set_config_file(const char *fn);
int get_config_int(const char *section, const char *name, int def);
int get_config_hex(const char *section, const char *name, int def);
const char *get_config_string(const char *section, const char *name, const char *def);
void set_config_int(const char *section, const char *name, int val);
void set_config_hex(const char *section, const char *name, int val);
void set_config_string(const char *section, const char *name, const char *val);
void ta_save_config(void);

/****************************** GRAPHICS ***********************************/

int set_gfx_mode(int card, int w, int h, int v_w, int v_h);
void set_clip(BITMAP *b, int x1, int y1, int x2, int y2);
void scroll_screen(int x, int y);

BITMAP *create_bitmap(int w, int h);
void destroy_bitmap(BITMAP *b);
void clear(BITMAP *b);
void blit(BITMAP *src, BITMAP *dst, int sx, int sy, int dx, int dy, int w, int h);
BITMAP *load_bmp(const char *fn, RGB *pal);
int save_bmp(const char *fn, BITMAP *b, RGB *pal);

void set_palette(RGB *p);
void set_palette_range(RGB *p, int from, int to, int vsync);
void get_palette(RGB *p);
void fade_in(RGB *p, int speed);
void fade_out(int speed);

int text_length(FONT *f, const char *s);
int text_height(FONT *f);
void textout_centre(BITMAP *b, FONT *f, const char *s, int x, int y, int color);

int play_fli(const char *fn, BITMAP *b, int loop, int (*callback)(void));

/****************************** DATAFILES **********************************/

DATAFILE *load_datafile(const char *fn);
DATAFILE *load_datafile_object(const char *fn, const char *name);
void unload_datafile(DATAFILE *d);

/****************************** SOUND **************************************/

int install_sound(void);
void set_volume(int digi, int midi);
void play_sample(SAMPLE *s, int vol, int pan, int freq, int loop);
void ta_play_music(const char *fn);

/****************************** TEXT CONSOLE *******************************/

void gotoxy(int x, int y);

#endif
