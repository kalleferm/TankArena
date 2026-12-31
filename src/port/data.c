/* Tank Arena SDL3 port: bitmaps, Allegro datafiles, fonts and FLI movies.

   The data files of the game (DATA/SOUND.DAT etc.) are in the datafile
   format of Allegro 3. They are read here as they are, so the original
   DATA directory can be used without converting anything.
*/

#include <SDL3/SDL.h>

#include <tank.h>

/****************************** BITMAPS ************************************/

BITMAP *create_bitmap(int w, int h)
{
  BITMAP *b;
  int i;

  b = malloc(sizeof(BITMAP));
  b->w = w, b->h = h;
  b->dat = calloc(w, h);
  b->line = malloc(sizeof(unsigned char *) * h);

  if (b->dat == NULL || b->line == NULL)
    error("Allocation error: unable to allocate bitmap.\n");

  for (i = 0; i < h; i++)
    b->line[i] = b->dat + i * w;

  return(b);
}

void destroy_bitmap(BITMAP *b)
{
  if (b != NULL)
  {
    free(b->line);
    free(b->dat);
    free(b);
  }
}

void clear(BITMAP *b)
{
  int y;

  for (y = 0; y < b->h; y++)
    memset(b->line[y], 0, b->w);
}

void blit(BITMAP *src, BITMAP *dst, int sx, int sy, int dx, int dy, int w, int h)
{
  if (sx < 0) w += sx, dx -= sx, sx = 0;
  if (sy < 0) h += sy, dy -= sy, sy = 0;
  if (dx < 0) w += dx, sx -= dx, dx = 0;
  if (dy < 0) h += dy, sy -= dy, dy = 0;
  if (sx + w > src->w) w = src->w - sx;
  if (sy + h > src->h) h = src->h - sy;
  if (dx + w > dst->w) w = dst->w - dx;
  if (dy + h > dst->h) h = dst->h - dy;

  if (w > 0)
    for (; h > 0; h--, sy++, dy++)
      memmove(dst->line[dy] + dx, src->line[sy] + sx, w);
}

/****************************** DATAFILES **********************************/

/* A datafile starts with "slh!" when all of it is compressed and "slh."
   when it is not. All numbers are stored with the high byte first.
*/

static unsigned get_long(const unsigned char *p)
{
  return(((unsigned)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]);
}

static int get_word(const unsigned char *p)
{
  return((short)((p[0] << 8) | p[1]));
}

/* LZSS with a 4096 byte ring buffer, as used by Allegro. If size is not
   known (0) everything is unpacked.
*/

static unsigned char *unpack(const unsigned char *src, int src_size, int size, int *out_size)
{
  enum { N = 4096, F = 18, THRESHOLD = 2 };
  unsigned char ring[N], *out, c;
  int cap = size > 0? size:src_size * 4 + 1024, n = 0, r = N - F;
  int i = 0, bit, k, pos, len, flags;

  out = allocate(cap);
  memset(ring, 0, sizeof(ring));

  while (i < src_size && (size == 0 || n < size))
  {
    flags = src[i++];

    for (bit = 0; bit < 8 && i < src_size; bit++, flags >>= 1)
    {
      if (flags & 1)
	pos = 0, len = 1;
      else
      {
	if (i + 1 >= src_size) { i = src_size; break; }

	pos = src[i] | ((src[i + 1] & 0xf0) << 4);
	len = (src[i + 1] & 0x0f) + THRESHOLD + 1;
	i += 2;
      }

      for (k = 0; k < len; k++)
      {
	c = (flags & 1)? src[i++]:ring[(pos + k) & (N - 1)];

	if (n >= cap)
	{
	  cap *= 2;
	  out = realloc(out, cap);
	  if (out == NULL) error("Allocation error while unpacking.\n");
	}

	out[n++] = c;
	ring[r] = c;
	r = (r + 1) & (N - 1);
      }
    }
  }

  *out_size = n;

  return(out);
}

struct FONT
{ struct
  { int w, h;
    unsigned char *dat;
  } glyph[224];
};

static void *read_sample(const unsigned char *p, int size)
{
  SAMPLE *s;

  if (size < 8) return(NULL);

  s = allocate(sizeof(SAMPLE));
  s->bits = get_word(p);
  s->freq = (unsigned short)get_word(p + 2);
  s->len = get_long(p + 4);

  if (s->bits != 8 || s->len > size - 8)
  {
    free(s);
    return(NULL);
  }

  s->data = allocate(s->len);
  memcpy(s->data, p + 8, s->len);

  return(s);
}

static void *read_font(const unsigned char *p, int size)
{
  FONT *f;
  int i, n = 2, w, h;

  /* Only proportional fonts are used by the game */

  if (size < 2 || get_word(p) > 0)
    return(NULL);

  f = allocate(sizeof(FONT));
  memset(f, 0, sizeof(FONT));

  for (i = 0; i < 224 && n + 4 <= size; i++)
  {
    w = get_word(p + n), h = get_word(p + n + 2);
    n += 4;

    if (w < 0 || h < 0 || n + w * h > size)
      break;

    f->glyph[i].w = w, f->glyph[i].h = h;
    f->glyph[i].dat = allocate(w * h + 1);
    memcpy(f->glyph[i].dat, p + n, w * h);
    n += w * h;
  }

  return(f);
}

#define ID(a,b,c,d) (((unsigned)(a) << 24) | ((b) << 16) | ((c) << 8) | (d))

DATAFILE *load_datafile(const char *fn)
{
  unsigned char *file, *data, *obj;
  int size, count, n = 0, p, cs, us, obj_size;
  unsigned type, prop;
  char name[32] = "";
  DATAFILE *d;
  FILE *f;

  f = fopen(fn, "rb");
  if (f == NULL) return(NULL);

  size = get_file_size(f);
  file = allocate(size + 1);
  fread(file, size, 1, f);
  fclose(f);

  if (size < 12)
  {
    free(file);
    return(NULL);
  }

  if (get_long(file) == ID('s','l','h','!'))
  {
    data = unpack(file + 4, size - 4, 0, &size);
    free(file);
  }
  else if (get_long(file) == ID('s','l','h','.'))
  {
    data = file;
    size -= 4;
    memmove(data, data + 4, size);
  }
  else
  {
    free(file);
    return(NULL);
  }

  if (size < 8 || get_long(data) != ID('A','L','L','.'))
  {
    free(data);
    return(NULL);
  }

  count = get_long(data + 4);
  if (count < 0 || count > 10000) count = 0;

  d = allocate(sizeof(DATAFILE) * (count + 1));
  memset(d, 0, sizeof(DATAFILE) * (count + 1));

  for (p = 8; n < count && p + 12 <= size; )
  {
    type = get_long(data + p);

    if (type == ID('p','r','o','p'))
    {
      prop = get_long(data + p + 4);
      cs = get_long(data + p + 8);
      p += 12;

      if (cs < 0 || p + cs > size) break;

      if (prop == ID('N','A','M','E'))
	snprintf(name, sizeof(name), "%.*s", cs, data + p);

      p += cs;
    }
    else
    {
      cs = get_long(data + p + 4);
      us = get_long(data + p + 8);
      p += 12;

      if (cs < 0 || p + cs > size) break;

      /* A negative size means this object is compressed on its own */

      if (us < 0)
	obj = unpack(data + p, cs, -us, &obj_size);
      else
      {
	obj_size = cs;
	obj = allocate(cs + 1);
	memcpy(obj, data + p, cs);
      }

      p += cs;

      d[n].type = type;
      d[n].size = obj_size;
      strcpy(d[n].name, name);
      name[0] = 0;

      if (type == ID('S','A','M','P'))
      {
	d[n].dat = read_sample(obj, obj_size);
	free(obj);
      }
      else if (type == ID('F','O','N','T'))
      {
	d[n].dat = read_font(obj, obj_size);
	free(obj);
      }
      else d[n].dat = obj;

      n++;
    }
  }

  d[n].type = -1;

  free(data);

  return(d);
}

static void free_object(DATAFILE *d)
{
  FONT *f;
  int i;

  if (d->dat == NULL)
    return;

  if (d->type == (int)ID('S','A','M','P'))
    free(((SAMPLE *)d->dat)->data);

  if (d->type == (int)ID('F','O','N','T'))
    for (f = d->dat, i = 0; i < 224; i++)
      free(f->glyph[i].dat);

  free(d->dat);
  d->dat = NULL;
}

void unload_datafile(DATAFILE *d)
{
  int i;

  if (d != NULL)
  {
    for (i = 0; d[i].type != -1; i++)
      free_object(&d[i]);

    free(d);
  }
}

/* Load a single object, the other objects of the file are thrown away */

DATAFILE *load_datafile_object(const char *fn, const char *name)
{
  DATAFILE *d, *r = NULL;
  int i;

  d = load_datafile(fn);
  if (d == NULL) return(NULL);

  for (i = 0; d[i].type != -1; i++)
    if (r == NULL && strcasecmp(d[i].name, name) == 0)
    {
      r = allocate(sizeof(DATAFILE) * 2);
      r[0] = d[i];
      r[1].type = -1, r[1].dat = NULL;
      d[i].dat = NULL;
    }

  unload_datafile(d);

  return(r);
}

/****************************** PICTURE FILES ******************************/

/* Load an 8 bit BMP. The name can be FILE.DAT#OBJECT for a BMP that is
   stored as an object in a datafile.
*/

BITMAP *load_bmp(const char *fn, RGB *pal)
{
  char file[MAX_PATH], *hash;
  SDL_Surface *s = NULL;
  SDL_Palette *sp;
  DATAFILE *d = NULL;
  BITMAP *b;
  int i, y;
  FILE *f;

  snprintf(file, sizeof(file), "%s", fn);

  if ((hash = strchr(file, '#')) != NULL)
  {
    *hash = 0;

    d = load_datafile_object(file, hash + 1);
    if (d == NULL) return(NULL);

    s = SDL_LoadBMP_IO(SDL_IOFromConstMem(d->dat, d->size), true);
  }
  else
  {
    unsigned char *data;
    int size;

    f = fopen(file, "rb");
    if (f == NULL) return(NULL);

    size = get_file_size(f);
    data = allocate(size + 1);
    fread(data, size, 1, f);
    fclose(f);

    s = SDL_LoadBMP_IO(SDL_IOFromConstMem(data, size), true);
    free(data);
  }

  if (s == NULL || s->format != SDL_PIXELFORMAT_INDEX8)
  {
    if (s != NULL) SDL_DestroySurface(s);
    unload_datafile(d);
    return(NULL);
  }

  b = create_bitmap(s->w, s->h);

  for (y = 0; y < s->h; y++)
    memcpy(b->line[y], (unsigned char *)s->pixels + y * s->pitch, s->w);

  if (pal != NULL)
  {
    memset(pal, 0, sizeof(PALETTE));

    if ((sp = SDL_GetSurfacePalette(s)) != NULL)
      for (i = 0; i < sp->ncolors && i < 256; i++)
      {
	pal[i].r = sp->colors[i].r >> 2;
	pal[i].g = sp->colors[i].g >> 2;
	pal[i].b = sp->colors[i].b >> 2;
      }
  }

  SDL_DestroySurface(s);
  unload_datafile(d);

  return(b);
}

int save_bmp(const char *fn, BITMAP *b, RGB *pal)
{
  SDL_Color colors[256];
  SDL_Palette *sp;
  SDL_Surface *s;
  int i, y, r;

  s = SDL_CreateSurface(b->w, b->h, SDL_PIXELFORMAT_INDEX8);
  if (s == NULL) return(-1);

  for (i = 0; i < 256; i++)
  {
    colors[i].r = pal[i].r << 2;
    colors[i].g = pal[i].g << 2;
    colors[i].b = pal[i].b << 2;
    colors[i].a = 255;
  }

  if ((sp = SDL_CreateSurfacePalette(s)) != NULL)
    SDL_SetPaletteColors(sp, colors, 0, 256);

  for (y = 0; y < b->h; y++)
    memcpy((unsigned char *)s->pixels + y * s->pitch, b->line[y], b->w);

  r = SDL_SaveBMP(s, fn)? 0:-1;

  SDL_DestroySurface(s);

  return(r);
}

/****************************** FONTS **************************************/

static int glyph_index(char c)
{
  int n = (unsigned char)c - ' ';

  return(n < 0 || n >= 224? 0:n);
}

int text_height(FONT *f)
{
  return(f->glyph[0].h);
}

int text_length(FONT *f, const char *s)
{
  int l = 0;

  for (; *s != 0; s++)
    l += f->glyph[glyph_index(*s)].w;

  return(l);
}

/* Text is written on a black background, the Allegro default */

void textout_centre(BITMAP *b, FONT *f, const char *s, int x, int y, int color)
{
  int i, j, n, px, py;

  x -= text_length(f, s) / 2;

  for (; *s != 0; s++)
  {
    n = glyph_index(*s);

    if (f->glyph[n].dat != NULL)
      for (j = 0; j < f->glyph[n].h; j++)
	for (i = 0; i < f->glyph[n].w; i++)
	{
	  px = x + i, py = y + j;

	  if (px >= 0 && px < b->w && py >= 0 && py < b->h)
	    b->line[py][px] = f->glyph[n].dat[j * f->glyph[n].w + i] != 0? color:0;
	}

    x += f->glyph[n].w;
  }
}

/****************************** FLI MOVIES *********************************/

#define FLI_MAGIC	0xaf11
#define FLC_MAGIC	0xaf12
#define FRAME_MAGIC	0xf1fa

static unsigned rd16(const unsigned char *p)
{
  return(p[0] | (p[1] << 8));
}

static unsigned rd32(const unsigned char *p)
{
  return(p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned)p[3] << 24));
}

static void fli_color(const unsigned char *p, const unsigned char *end, RGB *pal, int shift)
{
  int packets, c = 0, n, i;

  if (p + 2 > end) return;

  packets = rd16(p), p += 2;

  for (; packets > 0 && p + 2 <= end; packets--)
  {
    c += p[0];
    n = p[1];
    p += 2;

    if (n == 0) n = 256;

    for (i = 0; i < n && p + 3 <= end; i++, c++, p += 3)
      if (c < 256)
	pal[c].r = p[0] >> shift, pal[c].g = p[1] >> shift, pal[c].b = p[2] >> shift;
  }
}

#define put(x, y, c)	if ((x) >= 0 && (x) < b->w && (y) >= 0 && (y) < b->h) b->line[y][x] = (c)

static void fli_brun(const unsigned char *p, const unsigned char *end, BITMAP *b, int w, int h)
{
  int x, y, n;

  for (y = 0; y < h && p < end; y++)
  {
    p++;

    for (x = 0; x < w && p + 1 < end; )
    {
      n = (signed char)*p++;

      if (n >= 0)
      {
	for (; n > 0; n--, x++) put(x, y, *p);
	p++;
      }
      else for (; n < 0 && p < end; n++, x++, p++) put(x, y, *p);
    }
  }
}

static void fli_lc(const unsigned char *p, const unsigned char *end, BITMAP *b)
{
  int x, y, lines, packets, n;

  if (p + 4 > end) return;

  y = rd16(p), lines = rd16(p + 2), p += 4;

  for (; lines > 0 && p < end; lines--, y++)
  {
    packets = *p++;

    for (x = 0; packets > 0 && p + 1 < end; packets--)
    {
      x += *p++;
      n = (signed char)*p++;

      if (n >= 0)
	for (; n > 0 && p < end; n--, x++, p++) put(x, y, *p);
      else
      {
	for (; n < 0; n++, x++) put(x, y, *p);
	p++;
      }
    }
  }
}

static void fli_ss2(const unsigned char *p, const unsigned char *end, BITMAP *b, int w)
{
  int x, y = 0, lines, packets, n, op;

  if (p + 2 > end) return;

  lines = rd16(p), p += 2;

  for (; lines > 0 && p + 2 <= end; lines--, y++)
  {
    for (;;)
    {
      if (p + 2 > end) return;

      op = rd16(p), p += 2;

      if ((op & 0xc000) == 0xc000)
	y += 0x10000 - op;
      else if ((op & 0xc000) == 0x8000)
      {
	put(w - 1, y, op & 0xff);
      }
      else break;
    }

    for (packets = op, x = 0; packets > 0 && p + 2 <= end; packets--)
    {
      x += *p++;
      n = (signed char)*p++;

      if (n >= 0)
	for (; n > 0 && p + 2 <= end; n--, x += 2, p += 2)
	{ put(x, y, p[0]);
	  put(x + 1, y, p[1]);
	}
      else
      {
	if (p + 2 > end) return;

	for (; n < 0; n++, x += 2)
	{ put(x, y, p[0]);
	  put(x + 1, y, p[1]);
	}

	p += 2;
      }
    }
  }
}

int play_fli(const char *fn, BITMAP *b, int loop, int (*callback)(void))
{
  unsigned char *data, *p, *end, *frame_end, *c, *chunk_end;
  int size, frames, w, h, speed, magic, chunks, type, y, ret = FLI_OK;
  PALETTE pal;
  Uint64 next;
  FILE *f;

  (void)loop;

  f = fopen(fn, "rb");
  if (f == NULL) return(FLI_ERROR);

  size = get_file_size(f);
  data = allocate(size + 1);
  fread(data, size, 1, f);
  fclose(f);

  if (size < 128)
  {
    free(data);
    return(FLI_ERROR);
  }

  magic = rd16(data + 4);
  frames = rd16(data + 6);
  w = rd16(data + 8), h = rd16(data + 10);

  if (magic != FLI_MAGIC && magic != FLC_MAGIC)
  {
    free(data);
    return(FLI_ERROR);
  }

  /* The speed is in 1/70 seconds for FLI and in milliseconds for FLC */

  speed = rd32(data + 16);
  if (magic == FLI_MAGIC) speed = speed * 1000 / 70;
  if (speed <= 0) speed = 1000 / 14;

  get_palette(pal);

  p = data + 128, end = data + size;
  next = SDL_GetTicks();

  for (; frames > 0 && p + 16 <= end && ret == FLI_OK; )
  {
    frame_end = p + rd32(p);

    if (frame_end > end || frame_end < p + 16)
      break;

    if (rd16(p + 4) == FRAME_MAGIC)
    {
      chunks = rd16(p + 6);

      for (c = p + 16; chunks > 0 && c + 6 <= frame_end; chunks--, c = chunk_end)
      {
	chunk_end = c + rd32(c);
	type = rd16(c + 4);

	if (chunk_end > frame_end || chunk_end < c + 6)
	  break;

	switch (type)
	{
	  case 4:
	   fli_color(c + 6, chunk_end, pal, 2);
	   break;

	  case 7:
	   fli_ss2(c + 6, chunk_end, b, w);
	   break;

	  case 11:
	   fli_color(c + 6, chunk_end, pal, 0);
	   break;

	  case 12:
	   fli_lc(c + 6, chunk_end, b);
	   break;

	  case 13:
	   for (y = 0; y < h && y < b->h; y++)
	     memset(b->line[y], 0, w < b->w? w:b->w);
	   break;

	  case 15:
	   fli_brun(c + 6, chunk_end, b, w, h);
	   break;

	  case 16:
	   for (y = 0; y < h && y < b->h && c + 6 + (y + 1) * w <= chunk_end; y++)
	     memcpy(b->line[y], c + 6 + y * w, w < b->w? w:b->w);
	   break;
	}
      }

      set_palette(pal);
      ta_present();

      next += speed;

      do
      {
	if (callback != NULL && (ret = callback()) != FLI_OK)
	  break;

	ta_idle();

      } while (SDL_GetTicks() < next);

      frames--;
    }

    p = frame_end;
  }

  free(data);

  return(ret);
}
