/* Tank Arena SDL3 port: the drawing routines that were written in 386
   assembly or as inline assembly in the original.

   Replaces graph/sprites.s, graph/5x5text.c, graph/buffer.c,
   graph/mode13.c, graph/mode3.c, world/rawunder.s and check/raw_over.s.

   Pictures are b_size x b_size (33x33) bytes, 0xff is transparent.
*/

#include <tank.h>
#include <stdarg.h>
#include <ctype.h>

#define MASK 0xff

extern const unsigned char start_5x5_font[];
extern const int size_5x5_font;

void ta_text_mode(void);

/****************************** SPRITES ************************************/

/* Clip a picture at x, y against the buffer scr and run OP for every
   visible pixel. i, j is the position in the picture as seen on screen,
   SOURCE is the position in the picture data (this differs for the
   mirrored versions), d points into scr.
*/

#define SPRITE_LOOP(SOURCE, OP) \
  { int i, j, x0, y0, x1, y1; \
    unsigned char *d, c; \
    \
    if (layer == NULL) return; \
    \
    x0 = x < 0? -x:0; \
    y0 = y < 0? -y:0; \
    x1 = x + b_size > buf_x? buf_x - x:b_size; \
    y1 = y + b_size > buf_y? buf_y - y:b_size; \
    \
    for (j = y0; j < y1; j++) \
      for (i = x0, d = scr + (y + j) * buf_x + x + x0; i < x1; i++, d++) \
      { c = layer[SOURCE]; \
	OP; \
      } \
  }

#define NORMAL	(j * b_size + i)
#define FLIP_X	((b_size - 1 - j) * b_size + i)
#define FLIP_Y	(j * b_size + (b_size - 1 - i))
#define FLIP_XY ((b_size - 1 - j) * b_size + (b_size - 1 - i))

void b_first_layer(int x, int y, uchar *layer)
SPRITE_LOOP(NORMAL, *d = c)

void b_add_layer(int x, int y, uchar *layer)
SPRITE_LOOP(NORMAL, if (c != MASK) *d = c)

void b_set_layer(int x, int y, uchar *layer)
SPRITE_LOOP(NORMAL, if (c != MASK) *d |= 0x80)

void b_add_layer_set_high(int x, int y, uchar *layer)
SPRITE_LOOP(NORMAL, if (c != MASK) *d = c | 0x80)

void b_add_shadow(int x, int y, uchar *layer)
SPRITE_LOOP(NORMAL, if (c != MASK) *d = gray[*d])

void b_add_layer_x(int x, int y, uchar *layer)
SPRITE_LOOP(FLIP_X, if (c != MASK) *d = c)

void b_add_layer_y(int x, int y, uchar *layer)
SPRITE_LOOP(FLIP_Y, if (c != MASK) *d = c)

void b_add_layer_xy(int x, int y, uchar *layer)
SPRITE_LOOP(FLIP_XY, if (c != MASK) *d = c)

/****************************** BUFFER *************************************/

void b_bar(int x, int y, int nx, int ny, int color)
{
  if (x < 0) nx += x, x = 0;
  if (y < 0) ny += y, y = 0;
  if (x + nx > buf_x) nx = buf_x - x;
  if (y + ny > buf_y) ny = buf_y - y;

  if (nx > 0)
    for (; ny > 0; ny--, y++)
      memset(scr + y * buf_x + x, color, nx);
}

void b_convert(uchar *conv, uchar *table, int size)
{
  for (; size > 0; size--, conv++)
    *conv = table[*conv];
}

/****************************** 5x5 TEXT ***********************************/

static const unsigned char *letter(char c)
{
  int n = (unsigned char)c;

  if (n >= size_5x5_font) n = ' ';

  return(&start_5x5_font[n * 5]);
}

/* Write text with a black background */

static int overwrite_text(int x, int y, int color, char *text, uchar *addr, int res_x, int res_y)
{
  const unsigned char *l;
  int s = 0, i, j;
  uchar *d;

  if (y >= 0 && y < res_y - 4)
    for (; *text != 0; text++, x += 6, s += 6)
      if (x >= 0 && x < res_x - 6)
	for (j = 0, l = letter(*text); j < 5; j++)
	  for (i = 0, d = addr + x + (y + j) * res_x; i < 6; i++, d++)
	    *d = (l[j] & (0x80 >> i))? color:0;

  return(s);
}

/* Write text with a shadow */

static int write_text(int x, int y, int color, char *text, uchar *addr, int res_x, int res_y)
{
  const unsigned char *l;
  int s = 0, i, j;
  uchar *d;

  if (y >= 0 && y < res_y - 5)
    for (; *text != 0; text++, x += 6, s += 6)
      if (x >= 0 && x < res_x - 6)
	for (j = 0, l = letter(*text); j < 5; j++)
	  for (i = 0, d = addr + x + (y + j) * res_x; i < 6; i++, d++)
	    if (l[j] & (0x80 >> i))
	    { d[0] = color;
	      d[res_x + 1] = 0;
	    }

  return(s);
}

int b_overwrite_text(int x, int y, int color, char *text, ...)
{ char text_string[160];
  va_list arg;

  va_start(arg, text);
  vsnprintf(text_string, sizeof(text_string), text, arg);
  va_end(arg);

  return(overwrite_text(x, y, color, text_string, scr, buf_x, buf_y));
}

int b_write_text(int x, int y, int color, char *text, ...)
{ char text_string[160];
  va_list arg;

  va_start(arg, text);
  vsnprintf(text_string, sizeof(text_string), text, arg);
  va_end(arg);

  return(write_text(x, y, color, text_string, scr, buf_x, buf_y));
}

/****************************** MODE 13 ************************************/

/* These wrote straight into the video memory of the 320x200 mode, now
   they write into the screen bitmap.
*/

void m13_pixel(int x, int y, int color)
{
  if (x >= 0 && x < screen->w && y >= 0 && y < screen->h)
    screen->line[y][x] = color;
}

void m13_xpixel(int x, int y, int color)
{
  if (x >= 0 && x < screen->w && y >= 0 && y < screen->h)
    screen->line[y][x] ^= color;
}

static int clip_screen(int *x, int *y, int *nx, int *ny)
{
  if (*x < 0) *nx += *x, *x = 0;
  if (*y < 0) *ny += *y, *y = 0;
  if (*x + *nx > screen->w) *nx = screen->w - *x;
  if (*y + *ny > screen->h) *ny = screen->h - *y;

  return(*nx > 0 && *ny > 0);
}

void m13_bar(int x, int y, int nx, int ny, int color)
{
  if (clip_screen(&x, &y, &nx, &ny))
    for (; ny > 0; ny--, y++)
      memset(screen->line[y] + x, color, nx);
}

void m13_add_bar(int x, int y, int nx, int ny, int color)
{
  uchar *d;
  int i;

  if (clip_screen(&x, &y, &nx, &ny))
    for (; ny > 0; ny--, y++)
      for (i = 0, d = screen->line[y] + x; i < nx; i++, d++)
	*d += color;
}

void m13_add_image(int x, int y, int nx, int ny, uchar *img)
{
  int i, j;

  if (img != NULL)
    for (j = 0; j < ny; j++)
      for (i = 0; i < nx; i++, img++)
	if (*img != MASK)
	  m13_pixel(x + i, y + j, *img);
}

int m13_overwrite_text(int x, int y, int color, char *text, ...)
{ char text_string[160];
  va_list arg;

  va_start(arg, text);
  vsnprintf(text_string, sizeof(text_string), text, arg);
  va_end(arg);

  return(overwrite_text(x, y, color, text_string, screen->dat, screen->w, screen->h));
}

int m13_write_text(int x, int y, int color, char *text, ...)
{ char text_string[160];
  va_list arg;

  va_start(arg, text);
  vsnprintf(text_string, sizeof(text_string), text, arg);
  va_end(arg);

  return(write_text(x, y, color, text_string, screen->dat, screen->w, screen->h));
}

/****************************** MODE 3 *************************************/

/* The 80x25 text screen of the setup menu. Every cell has a character and
   a colour attribute (background in the high 4 bits). The cells are drawn
   with the 5x5 font, each cell is 8x16 pixels.
*/

#define TEXT_X 80
#define TEXT_Y 25

static unsigned char text_char[TEXT_X * TEXT_Y], text_attr[TEXT_X * TEXT_Y];

static const unsigned char text_colors[16][3] =
{ {0, 0, 0}, {0, 0, 170}, {0, 170, 0}, {0, 170, 170},
  {170, 0, 0}, {170, 0, 170}, {170, 85, 0}, {170, 170, 170},
  {85, 85, 85}, {85, 85, 255}, {85, 255, 85}, {85, 255, 255},
  {255, 85, 85}, {255, 85, 255}, {255, 255, 85}, {255, 255, 255}
};

#define in_text(x, y)	((x) >= 0 && (x) < TEXT_X && (y) >= 0 && (y) < TEXT_Y)

void m3_clear_screen(void)
{
  memset(text_char, ' ', sizeof(text_char));
  memset(text_attr, 0x07, sizeof(text_attr));
}

void m3_init(void)
{
  ta_text_mode();
  m3_clear_screen();
}

void m3_write_background(void)
{
  memset(text_char, 0xb0, sizeof(text_char));
  memset(text_attr, 0x1f, sizeof(text_attr));
}

void m3_write_shade(int x, int y, int nx, int ny)
{
  int i, j;

  for (j = y; j < y + ny; j++)
    for (i = x; i < x + nx; i++)
      if (in_text(i, j))
	text_attr[i + j * TEXT_X] = 0x07;
}

void m3_write_window(int x, int y, int nx, int ny, int color)
{
  static const unsigned char frame[] = {0xc9, 0xcd, 0xbb, 0xba, ' ', 0xba, 0xc8, 0xcd, 0xbc};
  int i, j, f;

  for (j = 0; j < ny; j++)
    for (i = 0; i < nx; i++)
      if (in_text(x + i, y + j))
      {
	f = (j == 0? 0:(j == ny - 1? 6:3)) + (i == 0? 0:(i == nx - 1? 2:1));

	text_char[x + i + (y + j) * TEXT_X] = frame[f];
	text_attr[x + i + (y + j) * TEXT_X] = color;
      }
}

void m3_write_text(int x, int y, char *text, ...)
{
  char text_string[160], *p;
  va_list arg;

  va_start(arg, text);
  vsnprintf(text_string, sizeof(text_string), text, arg);
  va_end(arg);

  for (p = text_string; *p != 0; p++, x++)
    if (in_text(x, y))
      text_char[x + y * TEXT_X] = *p;
}

void m3_write_bar(int x, int y, int nx, int ny, int xor_color)
{
  int i, j;

  for (j = y; j < y + ny; j++)
    for (i = x; i < x + nx; i++)
      if (in_text(i, j))
	text_attr[i + j * TEXT_X] ^= xor_color;
}

/* Draw the text screen into a 640x400 bitmap */

void m3_render(BITMAP *b)
{
  int cx, cy, i, j, fg, bg, c, left, right, up, down;
  const unsigned char *l;
  PALETTE p;
  uchar *d;

  if (b->w < TEXT_X * 8 || b->h < TEXT_Y * 16)
    return;

  for (i = 0; i < 16; i++)
  { p[i].r = text_colors[i][0] >> 2;
    p[i].g = text_colors[i][1] >> 2;
    p[i].b = text_colors[i][2] >> 2;
  }

  set_palette_range(p, 0, 15, FALSE);

  for (cy = 0; cy < TEXT_Y; cy++)
    for (cx = 0; cx < TEXT_X; cx++)
    {
      c = text_char[cx + cy * TEXT_X];
      fg = text_attr[cx + cy * TEXT_X] & 15;
      bg = text_attr[cx + cy * TEXT_X] >> 4;

      for (j = 0; j < 16; j++)
	memset(b->line[cy * 16 + j] + cx * 8, bg, 8);

      if (c == 0xb0)
      {
	/* shaded background */

	for (j = 0; j < 16; j += 2)
	  for (i = (j & 2); i < 8; i += 4)
	    b->line[cy * 16 + j][cx * 8 + i] = fg;
      }
      else if (c >= 0xb3 && c <= 0xda)
      {
	/* frame characters, drawn as lines from the centre of the cell */

	left = c == 0xcd || c == 0xbb || c == 0xbc;
	right = c == 0xcd || c == 0xc9 || c == 0xc8;
	up = c == 0xba || c == 0xc8 || c == 0xbc;
	down = c == 0xba || c == 0xc9 || c == 0xbb;

	for (i = left? 0:3; i < (right? 8:5); i++)
	  for (j = 7; j < 9; j++)
	    b->line[cy * 16 + j][cx * 8 + i] = fg;

	for (j = up? 0:7; j < (down? 16:9); j++)
	  for (i = 3; i < 5; i++)
	    b->line[cy * 16 + j][cx * 8 + i] = fg;
      }
      else if (c < size_5x5_font)
      {
	l = &start_5x5_font[toupper(c) * 5];

	for (j = 0; j < 10; j++)
	  for (i = 0, d = b->line[cy * 16 + 3 + j] + cx * 8 + 1; i < 6; i++, d++)
	    if (l[j / 2] & (0x80 >> i))
	      *d = fg;
      }
    }
}

/****************************** UNDERGROUND ********************************/

/* Functions to write structures into the buffer ubuf and to scroll it */

void s_write_picture(int x, int y, int sx, int sy, int nx, int ny, uchar *source)
{
  if (source == NULL || nx <= 0)
    return;

  for (; ny > 0; ny--, y++, sy++)
    memcpy(ubuf + y * buf_x + x, source + sy * b_size + sx, nx);
}

void s_add_picture(int x, int y, int sx, int sy, int nx, int ny, uchar *source)
{
  uchar *s, *d;
  int i;

  if (source == NULL)
    return;

  for (; ny > 0; ny--, y++, sy++)
    for (i = 0, s = source + sy * b_size + sx, d = ubuf + y * buf_x + x; i < nx; i++, s++, d++)
      if (*s != MASK)
	*d = *s;
}

void s_move_left(int n)
{
  int y;

  for (y = 0; y < buf_y; y++)
    memmove(ubuf + y * buf_x, ubuf + y * buf_x + n, buf_x - n);
}

void s_move_right(int n)
{
  int y;

  for (y = 0; y < buf_y; y++)
    memmove(ubuf + y * buf_x + n, ubuf + y * buf_x, buf_x - n);
}

void s_move_up(int n)
{
  memmove(ubuf, ubuf + n * buf_x, (buf_y - n) * buf_x);
}

void s_move_down(int n)
{
  memmove(ubuf + n * buf_x, ubuf, (buf_y - n) * buf_x);
}

/* Which of the four background pictures to use for a block. The original
   used the bytes of its own program code as a random table, here a hash
   of the position gives the same kind of fixed random pattern.
*/

int _bkground(int x, int y)
{
  unsigned h = (unsigned)x * 0x9e3779b1u ^ (unsigned)y * 0x85ebca6bu;

  h ^= h >> 15;
  h *= 0x2c1b3c6du;
  h ^= h >> 12;

  return(h & 3);
}

/****************************** OVERLAP ************************************/

/* Pixel precise collisions: count the pixels that are not transparent in
   both pictures, in a region of nx columns and ny rows.
*/

static int check_overlap(uchar *p1, uchar *p2, int nx, int ny)
{
  int n = 0, i;

  if (nx <= 0 || ny <= 0 || nx > b_size || ny > b_size)
    return(0);

  for (; ny > 0; ny--, p1 += b_size - nx, p2 += b_size - nx)
    for (i = 0; i < nx; i++, p1++, p2++)
      if (*p1 != MASK && *p2 != MASK)
	n++;

  return(n);
}

int overlap_rb(uchar *p1, int x, int y, uchar *p2)
{
  return(check_overlap(p1, p2 + y * b_size + x, b_size - x, b_size - y));
}

int overlap_lb(uchar *p1, int x, int y, uchar *p2)
{
  return(check_overlap(p1 + b_size - x, p2 + y * b_size, x, b_size - y));
}

int overlap_rt(uchar *p1, int x, int y, uchar *p2)
{
  return(check_overlap(p1 + (b_size - y) * b_size, p2 + x, b_size - x, y));
}

int overlap_lt(uchar *p1, int x, int y, uchar *p2)
{
  return(check_overlap(p1 + (b_size - y) * b_size + (b_size - x), p2, x, y));
}
