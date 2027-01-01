/* Tank Arena SDL3 port: window, screen, keyboard, mouse, joystick, timer,
   files and configuration.

   The game draws into an 8 bit screen bitmap, exactly as it did under DOS.
   Here that bitmap is converted through the current palette and shown in
   an SDL window. The game is full of loops that wait for a key or for the
   timer, so the screen is shown and events are handled whenever the game
   asks for a key or waits (see ta_poll).
*/

#include <SDL3/SDL.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include <ctype.h>

#include <tank.h>
#include <dir.h>

BITMAP *screen = NULL;
PALETTE black_palette;

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture;
static int tex_w, tex_h, view_h;
static Uint32 *rgb_buffer;
static Uint32 rgb_palette[256];
static PALETTE current_palette;
static Uint64 last_present;
static int text_mode_active;

void m3_render(BITMAP *b);

/****************************** KEYBOARD ***********************************/

/* The game works with the scan codes of a PC keyboard (set 1). A released
   key has bit 7 set, extended keys have 0xe0 in the high byte.
*/

#define KEY_BUFFER_SIZE 64

static unsigned key_buffer[KEY_BUFFER_SIZE];
static char key_chars[KEY_BUFFER_SIZE];	/* what the key types on this keyboard, or 0 */
static int last_char = 0;
static int key_start, key_end;

static unsigned translate_key(SDL_Scancode s)
{
  if (s >= SDL_SCANCODE_1 && s <= SDL_SCANCODE_9)
    return 0x02 + (s - SDL_SCANCODE_1);

  if (s >= SDL_SCANCODE_F1 && s <= SDL_SCANCODE_F10)
    return 0x3b + (s - SDL_SCANCODE_F1);

  switch (s)
  {
    case SDL_SCANCODE_ESCAPE:	    return 0x01;
    case SDL_SCANCODE_0:	    return 0x0b;
    case SDL_SCANCODE_MINUS:	    return 0x0c;
    case SDL_SCANCODE_EQUALS:	    return 0x0d;
    case SDL_SCANCODE_BACKSPACE:    return 0x0e;
    case SDL_SCANCODE_TAB:	    return 0x0f;
    case SDL_SCANCODE_Q:	    return 0x10;
    case SDL_SCANCODE_W:	    return 0x11;
    case SDL_SCANCODE_E:	    return 0x12;
    case SDL_SCANCODE_R:	    return 0x13;
    case SDL_SCANCODE_T:	    return 0x14;
    case SDL_SCANCODE_Y:	    return 0x15;
    case SDL_SCANCODE_U:	    return 0x16;
    case SDL_SCANCODE_I:	    return 0x17;
    case SDL_SCANCODE_O:	    return 0x18;
    case SDL_SCANCODE_P:	    return 0x19;
    case SDL_SCANCODE_LEFTBRACKET:  return 0x1a;
    case SDL_SCANCODE_RIGHTBRACKET: return 0x1b;
    case SDL_SCANCODE_RETURN:	    return 0x1c;
    case SDL_SCANCODE_LCTRL:	    return 0x1d;
    case SDL_SCANCODE_A:	    return 0x1e;
    case SDL_SCANCODE_S:	    return 0x1f;
    case SDL_SCANCODE_D:	    return 0x20;
    case SDL_SCANCODE_F:	    return 0x21;
    case SDL_SCANCODE_G:	    return 0x22;
    case SDL_SCANCODE_H:	    return 0x23;
    case SDL_SCANCODE_J:	    return 0x24;
    case SDL_SCANCODE_K:	    return 0x25;
    case SDL_SCANCODE_L:	    return 0x26;
    case SDL_SCANCODE_SEMICOLON:    return 0x27;
    case SDL_SCANCODE_APOSTROPHE:   return 0x28;
    case SDL_SCANCODE_GRAVE:	    return 0x29;
    case SDL_SCANCODE_LSHIFT:	    return 0x2a;
    case SDL_SCANCODE_BACKSLASH:    return 0x2b;
    case SDL_SCANCODE_Z:	    return 0x2c;
    case SDL_SCANCODE_X:	    return 0x2d;
    case SDL_SCANCODE_C:	    return 0x2e;
    case SDL_SCANCODE_V:	    return 0x2f;
    case SDL_SCANCODE_B:	    return 0x30;
    case SDL_SCANCODE_N:	    return 0x31;
    case SDL_SCANCODE_M:	    return 0x32;
    case SDL_SCANCODE_COMMA:	    return 0x33;
    case SDL_SCANCODE_PERIOD:	    return 0x34;
    case SDL_SCANCODE_SLASH:	    return 0x35;
    case SDL_SCANCODE_RSHIFT:	    return 0x36;
    case SDL_SCANCODE_KP_MULTIPLY:  return 0x37;
    case SDL_SCANCODE_LALT:	    return 0x38;
    case SDL_SCANCODE_SPACE:	    return 0x39;
    case SDL_SCANCODE_CAPSLOCK:     return 0x3a;
    case SDL_SCANCODE_NUMLOCKCLEAR: return 0x45;
    case SDL_SCANCODE_SCROLLLOCK:   return 0x46;
    case SDL_SCANCODE_KP_7:	    return 0x47;
    case SDL_SCANCODE_KP_8:	    return 0x48;
    case SDL_SCANCODE_KP_9:	    return 0x49;
    case SDL_SCANCODE_KP_MINUS:     return 0x4a;
    case SDL_SCANCODE_KP_4:	    return 0x4b;
    case SDL_SCANCODE_KP_5:	    return 0x4c;
    case SDL_SCANCODE_KP_6:	    return 0x4d;
    case SDL_SCANCODE_KP_PLUS:	    return 0x4e;
    case SDL_SCANCODE_KP_1:	    return 0x4f;
    case SDL_SCANCODE_KP_2:	    return 0x50;
    case SDL_SCANCODE_KP_3:	    return 0x51;
    case SDL_SCANCODE_KP_0:	    return 0x52;
    case SDL_SCANCODE_KP_PERIOD:    return 0x53;
    case SDL_SCANCODE_F11:	    return 0x57;
    case SDL_SCANCODE_F12:	    return 0x58;
    case SDL_SCANCODE_KP_ENTER:     return 0xe01c;
    case SDL_SCANCODE_RCTRL:	    return 0xe01d;
    case SDL_SCANCODE_KP_DIVIDE:    return 0xe035;
    case SDL_SCANCODE_PRINTSCREEN:  return 0xe037;
    case SDL_SCANCODE_RALT:	    return 0xe038;
    case SDL_SCANCODE_HOME:	    return 0xe047;
    case SDL_SCANCODE_UP:	    return 0xe048;
    case SDL_SCANCODE_PAGEUP:	    return 0xe049;
    case SDL_SCANCODE_LEFT:	    return 0xe04b;
    case SDL_SCANCODE_RIGHT:	    return 0xe04d;
    case SDL_SCANCODE_END:	    return 0xe04f;
    case SDL_SCANCODE_DOWN:	    return 0xe050;
    case SDL_SCANCODE_PAGEDOWN:     return 0xe051;
    case SDL_SCANCODE_INSERT:	    return 0xe052;
    case SDL_SCANCODE_DELETE:	    return 0xe053;
    default:			    return 0;
  }
}

static void store_key(unsigned k, int ch)
{
  int next = (key_end + 1) % KEY_BUFFER_SIZE;

  if (next != key_start)
  {
    key_buffer[key_end] = k;
    key_chars[key_end] = (char)ch;
    key_end = next;
  }
}

void ta_store_key(unsigned k)
{
  store_key(k, 0);
}

/* The character that the key that scan_key or wait_key returned last types
   with the keyboard layout of this computer, 0 when that is not known.
*/

int ta_key_char(void)
{
  return(last_char);
}

int init_keyboard(void)
{
  key_start = key_end = 0;

  return(TRUE);
}

void deinit_keyboard(void)
{
}

unsigned scan_key(void)
{
  unsigned k;

  ta_poll();

  if (key_start == key_end)
    return(0xffff);

  k = key_buffer[key_start];
  last_char = key_chars[key_start];
  key_start = (key_start + 1) % KEY_BUFFER_SIZE;

  return(k);
}

unsigned wait_key(void)
{
  unsigned k;

  for (;;)
  {
    k = scan_key();

    if (k == 0xffff)
      ta_idle();
    else if ((k & 0x80) == 0)
      return(k);
  }
}

void clear_key_buffer(void)
{
  ta_poll();

  key_start = key_end = 0;
}

/****************************** MOUSE **************************************/

static SDL_FRect view_rect;

int reset_mouse(void)
{
  return(TRUE);
}

int get_mouse(int *x, int *y)
{
  SDL_MouseButtonFlags b;
  float fx, fy;
  int r = 0;

  ta_poll();

  b = SDL_GetMouseState(&fx, &fy);

  if (screen != NULL && view_rect.w > 0 && view_rect.h > 0)
  {
    *x = (int)((fx - view_rect.x) * screen->w / view_rect.w);
    *y = (int)((fy - view_rect.y) * view_h / view_rect.h);

    if (*x < 0) *x = 0;
    if (*x > screen->w - 1) *x = screen->w - 1;
    if (*y < 0) *y = 0;
    if (*y > view_h - 1) *y = view_h - 1;
  }
  else *x = 0, *y = 0;

  if (b & SDL_BUTTON_LMASK) r |= 1;
  if (b & SDL_BUTTON_RMASK) r |= 2;
  if (b & SDL_BUTTON_MMASK) r |= 4;

  return(r);
}

/****************************** JOYSTICK ***********************************/

/* The game expects the two analog joysticks of the PC game port. Stick 0
   is the first joystick SDL finds, stick 1 the second.
*/

static SDL_Joystick *sticks[2];
static int last_stick;

static void open_joysticks(void)
{
  SDL_JoystickID *ids;
  int count = 0, i;

  ids = SDL_GetJoysticks(&count);

  for (i = 0; i < 2; i++)
    if (sticks[i] == NULL && ids != NULL && i < count)
      sticks[i] = SDL_OpenJoystick(ids[i]);

  SDL_free(ids);
}

int detect_joystick(int j)
{
  open_joysticks();

  return(j >= 0 && j < 2 && sticks[j] != NULL);
}

void read_joystick(int j, int *x, int *y)
{
  *x = 32768, *y = 32768;

  last_stick = j;

  if (j >= 0 && j < 2 && sticks[j] != NULL)
  {
    *x = SDL_GetJoystickAxis(sticks[j], 0) + 32768;
    *y = SDL_GetJoystickAxis(sticks[j], 1) + 32768;
  }
}

int read_joy_buttons(void)
{
  SDL_Joystick *s = sticks[last_stick & 1];
  int i, r = 0;

  if (s != NULL)
    for (i = 0; i < 4; i++)
      if (SDL_GetJoystickButton(s, i))
	r |= 1 << i;

  return(r);
}

/****************************** TIMER **************************************/

/* The original used a 100 Hz timer interrupt that stopped counting while
   the game was paused.
*/

volatile int game_pause = FALSE;

static Uint64 timer_last;
static double timer_value;

int ta_timer(void)
{
  Uint64 now = SDL_GetTicksNS();

  if (!game_pause)
    timer_value += (double)(now - timer_last) * sec / 1e9;

  timer_last = now;

  return((int)timer_value);
}

int init_game_timer(void)
{
  timer_last = SDL_GetTicksNS();

  return(TRUE);
}

void rest(int ms)
{
  Uint64 end = SDL_GetTicks() + ms;

  while (SDL_GetTicks() < end)
    ta_idle();
}

void vsync(void)
{
  ta_present();
}

void ta_idle(void)
{
  ta_poll();
  SDL_Delay(1);
}

/****************************** SCREEN *************************************/

static void fatal(const char *msg)
{
  fprintf(stderr, "%s: %s\n", msg, SDL_GetError());
  exit(1);
}

void allegro_init(void)
{
  if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_JOYSTICK))
    fatal("Unable to start SDL");

  window = SDL_CreateWindow("Tank Arena", 960, 720, SDL_WINDOW_RESIZABLE);
  if (window == NULL) fatal("Unable to open window");

  renderer = SDL_CreateRenderer(window, NULL);
  if (renderer == NULL) fatal("Unable to create renderer");

  SDL_SetRenderVSync(renderer, 0);
  SDL_HideCursor();

  memset(black_palette, 0, sizeof(black_palette));

  set_gfx_mode(GFX_VGA, 320, 200, 0, 0);
  set_palette(black_palette);

  atexit(allegro_exit);
}

void allegro_exit(void)
{
  static int done = FALSE;

  if (!done)
  {
    done = TRUE;
    SDL_Quit();
  }
}

int set_gfx_mode(int card, int w, int h, int v_w, int v_h)
{
  int total_h = v_h > h? v_h:h;

  (void)card, (void)v_w;

  text_mode_active = FALSE;

  if (screen != NULL)
    destroy_bitmap(screen);

  screen = create_bitmap(w, total_h);
  clear(screen);

  if (texture != NULL)
    SDL_DestroyTexture(texture);

  tex_w = w, tex_h = h, view_h = h;

  texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
  if (texture == NULL) fatal("Unable to create screen texture");

  SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);

  free(rgb_buffer);
  rgb_buffer = malloc(sizeof(Uint32) * w * h);

  return(0);
}

/* Switch to the 80x25 text screen used by the setup menu, it is drawn
   in graph/mode3.c into a 640x400 screen.
*/

void ta_text_mode(void)
{
  if (!text_mode_active)
  {
    set_gfx_mode(GFX_VGA, 640, 400, 0, 0);
    text_mode_active = TRUE;
  }
}

void set_clip(BITMAP *b, int x1, int y1, int x2, int y2)
{
  (void)b, (void)x1, (void)y1, (void)x2, (void)y2;
}

void scroll_screen(int x, int y)
{
  (void)x, (void)y;
}

void ta_present(void)
{
  int out_w, out_h, x, y;
  unsigned char *s;
  Uint32 *d;

  if (screen == NULL || texture == NULL)
    return;

  if (text_mode_active)
    m3_render(screen);
  else
    ta_online_screen(screen, tex_w, tex_h);

  for (y = 0, d = rgb_buffer; y < tex_h; y++)
    for (x = 0, s = screen->line[y]; x < tex_w; x++)
      *d++ = rgb_palette[*s++];

  SDL_UpdateTexture(texture, NULL, rgb_buffer, tex_w * sizeof(Uint32));

  /* All modes of the game were meant for a 4:3 monitor */

  SDL_GetRenderOutputSize(renderer, &out_w, &out_h);

  if (out_w * 3 > out_h * 4)
  {
    view_rect.h = out_h;
    view_rect.w = out_h * 4.0f / 3.0f;
  }
  else
  {
    view_rect.w = out_w;
    view_rect.h = out_w * 3.0f / 4.0f;
  }

  view_rect.x = (out_w - view_rect.w) / 2;
  view_rect.y = (out_h - view_rect.h) / 2;

  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  SDL_RenderTexture(renderer, texture, NULL, &view_rect);
  SDL_RenderPresent(renderer);

  /* get_mouse works in window coordinates */

  {
    int win_w, win_h;

    SDL_GetWindowSize(window, &win_w, &win_h);

    if (out_w > 0 && out_h > 0)
    {
      view_rect.x = view_rect.x * win_w / out_w;
      view_rect.w = view_rect.w * win_w / out_w;
      view_rect.y = view_rect.y * win_h / out_h;
      view_rect.h = view_rect.h * win_h / out_h;
    }
  }

  last_present = SDL_GetTicksNS();
}

/****************************** TEST SCRIPT ********************************/

/* For testing without a keyboard: TANKARENA_TEST names a file with lines
   "<milliseconds> key <scan code in hex>", "<milliseconds> down <code>",
   "<milliseconds> up <code>", "<milliseconds> shot <file.bmp>" and
   "<milliseconds> quit". The times are counted from the start.
*/

static FILE *test_script;
static Uint64 test_time;
static char test_command[16], test_arg[128];

static void next_test_line(void)
{
  unsigned ms;

  test_command[0] = 0;

  if (test_script != NULL && fscanf(test_script, "%u %15s %127s", &ms, test_command, test_arg) == 3)
    test_time = ms;
  else if (test_script != NULL)
  {
    fclose(test_script);
    test_script = NULL;
  }
}

static void run_test_script(void)
{
  static int started = FALSE;
  PALETTE p;
  unsigned k;

  if (!started)
  {
    started = TRUE;

    if (getenv("TANKARENA_TEST") != NULL)
      test_script = fopen(getenv("TANKARENA_TEST"), "r");

    next_test_line();
  }

  while (test_script != NULL && SDL_GetTicks() >= test_time)
  {
    k = strtoul(test_arg, NULL, 16);

    if (strcmp(test_command, "key") == 0)
      store_key(k, 0), store_key(k | 0x80, 0);
    else if (strcmp(test_command, "down") == 0)
      store_key(k, 0);
    else if (strcmp(test_command, "up") == 0)
      store_key(k | 0x80, 0);
    else if (strcmp(test_command, "shot") == 0)
    {
      get_palette(p);
      save_bmp(test_arg, screen, p);
    }
    else if (strcmp(test_command, "quit") == 0)
      exit(0);

    next_test_line();
  }
}

void ta_poll(void)
{
  SDL_Event e;
  unsigned k;

  run_test_script();
  ta_phone_poll();
  ta_online_poll();

  while (SDL_PollEvent(&e))
    switch (e.type)
    {
      case SDL_EVENT_QUIT:
	save_settings();
	exit(0);
	break;

      case SDL_EVENT_KEY_DOWN:
	if (e.key.scancode == SDL_SCANCODE_RETURN && (e.key.mod & SDL_KMOD_ALT))
	{
	  if (!e.key.repeat)
	    SDL_SetWindowFullscreen(window, !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
	}
	else if ((k = translate_key(e.key.scancode)) != 0)
	{
	  SDL_Keycode c = SDL_GetKeyFromScancode(e.key.scancode, e.key.mod, false);

	  store_key(k, c >= 32 && c < 127? (int)c : 0);
	}
	break;

      case SDL_EVENT_KEY_UP:
	if ((k = translate_key(e.key.scancode)) != 0)
	  store_key(k | 0x80, 0);
	break;

      case SDL_EVENT_JOYSTICK_ADDED:
	open_joysticks();
	break;
    }

  /* Show the screen at most 125 times a second */

  if (SDL_GetTicksNS() - last_present >= 8000000)
    ta_present();
}

/****************************** PALETTE ************************************/

/* Palette entries are 6 bit, as on a VGA card */

static void update_rgb(int from, int to)
{
  int i, r, g, b;

  for (i = from; i <= to; i++)
  {
    r = current_palette[i].r & 63, g = current_palette[i].g & 63, b = current_palette[i].b & 63;

    r = (r << 2) | (r >> 4), g = (g << 2) | (g >> 4), b = (b << 2) | (b >> 4);

    rgb_palette[i] = 0xff000000u | (r << 16) | (g << 8) | b;
  }
}

void set_palette(RGB *p)
{
  memcpy(current_palette, p, sizeof(PALETTE));
  update_rgb(0, 255);
}

void set_palette_range(RGB *p, int from, int to, int vs)
{
  int i;

  (void)vs;

  for (i = from; i <= to; i++)
    current_palette[i] = p[i];

  update_rgb(from, to);
}

void get_palette(RGB *p)
{
  memcpy(p, current_palette, sizeof(PALETTE));
}

static void fade(RGB *from, RGB *to, int speed)
{
  PALETTE p;
  int c, i;

  for (c = 0; c < 64; c += speed)
  {
    for (i = 0; i < 256; i++)
    {
      p[i].r = from[i].r + (to[i].r - from[i].r) * c / 64;
      p[i].g = from[i].g + (to[i].g - from[i].g) * c / 64;
      p[i].b = from[i].b + (to[i].b - from[i].b) * c / 64;
    }

    set_palette(p);
    ta_present();
    ta_poll();
    SDL_Delay(14);
  }

  set_palette(to);
}

void fade_in(RGB *p, int speed)
{
  fade(black_palette, p, speed);
}

void fade_out(int speed)
{
  PALETTE p;

  get_palette(p);
  fade(p, black_palette, speed);
}

/****************************** FILES **************************************/

/* The data files were made on DOS, where upper and lower case in file
   names are the same. Search the directory when a name is not found.
*/

static int resolve_path(const char *fn, char *out, size_t size)
{
  char part[128], dir[512];
  const char *p = fn, *e;
  struct dirent *de;
  struct stat st;
  int found;
  DIR *d;

  if (strlen(fn) >= size)
    return(FALSE);

  strcpy(out, fn);

  if (stat(out, &st) == 0)
    return(TRUE);

  out[0] = 0;

  while (*p != 0)
  {
    e = strchr(p, '/');
    if (e == NULL) e = p + strlen(p);

    if ((size_t)(e - p) >= sizeof(part))
      return(FALSE);

    memcpy(part, p, e - p);
    part[e - p] = 0;

    snprintf(dir, sizeof(dir), "%s", out[0] == 0? ".":out);

    found = FALSE;

    if ((d = opendir(dir)) != NULL)
    {
      while ((de = readdir(d)) != NULL)
	if (strcasecmp(de->d_name, part) == 0)
	{
	  strcpy(part, de->d_name);
	  found = TRUE;
	  break;
	}

      closedir(d);
    }

    if (strlen(out) + strlen(part) + 2 >= size)
      return(FALSE);

    if (out[0] != 0) strcat(out, "/");
    strcat(out, part);

    if (!found)
    {
      /* A new file, keep the rest of the name as given */

      if (strlen(out) + strlen(e) + 1 >= size)
	return(FALSE);

      strcat(out, e);

      return(FALSE);
    }

    p = *e == '/'? e + 1:e;
  }

  return(TRUE);
}

#undef fopen

FILE *ta_fopen(const char *fn, const char *mode)
{
  char path[512], m[8];
  int i, j;

  /* No text mode translation outside DOS */

  for (i = 0, j = 0; mode[i] != 0 && j < 6; i++)
    if (mode[i] != 't')
      m[j++] = mode[i];

  m[j] = 0;

  if (!resolve_path(fn, path, sizeof(path)) && path[0] == 0)
    return(NULL);

  return(fopen(path, m));
}

int ta_file_exists(const char *fn)
{
  char path[512];

  return(resolve_path(fn, path, sizeof(path)));
}

int findnext(struct ffblk *ff)
{
  struct dirent *de;
  size_t l, el = strlen(ff->ta_ext);

  if (ff->ta_dir == NULL)
    return(-1);

  while ((de = readdir(ff->ta_dir)) != NULL)
  {
    l = strlen(de->d_name);

    /* The game expects DOS names of at most 8 characters and an extension */

    if (l > el && l - el <= 8 && strcasecmp(de->d_name + l - el, ff->ta_ext) == 0)
    {
      strcpy(ff->ff_name, de->d_name);
      return(0);
    }
  }

  closedir(ff->ta_dir);
  ff->ta_dir = NULL;

  return(-1);
}

/* Only masks of the form DIRECTORY/[star].EXT are used by the game */

int findfirst(const char *mask, struct ffblk *ff, int attrib)
{
  char dir[128], path[512];
  const char *star = strchr(mask, '*');

  (void)attrib;

  memset(ff, 0, sizeof(*ff));

  if (star == NULL || star == mask || (size_t)(star - mask) >= sizeof(dir))
    return(-1);

  memcpy(dir, mask, star - mask - 1);
  dir[star - mask - 1] = 0;

  snprintf(ff->ta_ext, sizeof(ff->ta_ext), "%s", star + 1);

  if (!resolve_path(dir, path, sizeof(path)))
    return(-1);

  ff->ta_dir = opendir(path);

  return(findnext(ff));
}

/* Go to the directory that holds DATA, MAPS and FLI */

void ta_find_data(const char *argv0)
{
  const char *base = SDL_GetBasePath();
  const char *env = getenv("TANKARENA_DIR");
  char path[1024];
  int i;

  (void)argv0;

  if (env != NULL && chdir(env) == 0 && ta_file_exists("DATA/PICTURES.DAT"))
    return;

  if (ta_file_exists("DATA/PICTURES.DAT"))
    return;

  if (base != NULL)
  {
    snprintf(path, sizeof(path), "%s", base);

    for (i = 0; i < 5; i++)
    {
      if (chdir(path) == 0 && ta_file_exists("DATA/PICTURES.DAT"))
	return;

      if (strlen(path) + 4 >= sizeof(path))
	break;

      strcat(path, "../");
    }
  }

  fprintf(stderr, "Unable to find the Tank Arena data files (DATA/PICTURES.DAT).\n"
		  "Start the game from its own directory or set TANKARENA_DIR.\n");
  exit(1);
}

#ifdef _WIN32

/* A simple random generator (xorshift), 31 bits like random() */

static unsigned random_state = 2463534242u;

long ta_random(void)
{
  random_state ^= random_state << 13;
  random_state ^= random_state >> 17;
  random_state ^= random_state << 5;

  return((long)(random_state >> 1));
}

void ta_srandom(unsigned seed)
{
  random_state = seed != 0? seed:2463534242u;
}

#else

char *strupr(char *s)
{
  char *p;

  for (p = s; *p != 0; p++)
    *p = toupper((unsigned char)*p);

  return(s);
}

#endif

void gotoxy(int x, int y)
{
  (void)x, (void)y;
}

/****************************** CONFIG *************************************/

/* A simple name=value file, all settings of the game are in one section */

#define MAX_CONFIG 128

static struct
{ char name[32], value[96];
} config[MAX_CONFIG];

static int num_config;
static char config_file[128] = "tank.cfg";

void set_config_file(const char *fn)
{
  char line[160], *eq, *e;
  FILE *f;

  snprintf(config_file, sizeof(config_file), "%s", fn);

  num_config = 0;

  f = ta_fopen(fn, "r");
  if (f == NULL) return;

  while (fgets(line, sizeof(line), f) != NULL && num_config < MAX_CONFIG)
  {
    eq = strchr(line, '=');
    if (eq == NULL || line[0] == '[') continue;

    *eq = 0;

    for (e = eq - 1; e >= line && isspace((unsigned char)*e); e--) *e = 0;
    for (eq++; *eq != 0 && isspace((unsigned char)*eq); eq++);
    for (e = eq + strlen(eq) - 1; e >= eq && isspace((unsigned char)*e); e--) *e = 0;

    snprintf(config[num_config].name, sizeof(config[0].name), "%s", line);
    snprintf(config[num_config].value, sizeof(config[0].value), "%s", eq);
    num_config++;
  }

  fclose(f);
}

static int find_config(const char *name)
{
  int i;

  for (i = 0; i < num_config; i++)
    if (strcmp(config[i].name, name) == 0)
      return(i);

  return(-1);
}

const char *get_config_string(const char *section, const char *name, const char *def)
{
  int i = find_config(name);

  (void)section;

  return(i < 0? def:config[i].value);
}

int get_config_int(const char *section, const char *name, int def)
{
  int i = find_config(name);

  (void)section;

  return(i < 0? def:(int)strtol(config[i].value, NULL, 10));
}

int get_config_hex(const char *section, const char *name, int def)
{
  int i = find_config(name);

  (void)section;

  return(i < 0? def:(int)strtol(config[i].value, NULL, 16));
}

void set_config_string(const char *section, const char *name, const char *val)
{
  int i = find_config(name);

  (void)section;

  if (i < 0)
  {
    if (num_config >= MAX_CONFIG) return;

    i = num_config++;
    snprintf(config[i].name, sizeof(config[0].name), "%s", name);
  }

  snprintf(config[i].value, sizeof(config[0].value), "%s", val);
}

void set_config_int(const char *section, const char *name, int val)
{
  char str[16];

  snprintf(str, sizeof(str), "%d", val);
  set_config_string(section, name, str);
}

void set_config_hex(const char *section, const char *name, int val)
{
  char str[16];

  snprintf(str, sizeof(str), "%X", val);
  set_config_string(section, name, str);
}

void ta_save_config(void)
{
  FILE *f;
  int i;

  f = ta_fopen(config_file, "w");
  if (f == NULL) return;

  fprintf(f, "[tank]\n");

  for (i = 0; i < num_config; i++)
    fprintf(f, "%s = %s\n", config[i].name, config[i].value);

  fclose(f);
}
