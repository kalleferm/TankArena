/* Tank Arena SDL3 port: two players over the internet.

   One player is the host (option -HOST): this computer runs the game, as
   always. The other player joins (option -JOIN=address) with the same
   program, but there it only shows pictures and sends keys:

   - The host sends what the other player has to see. In the menus that is
     the screen of the host. In a two player game there is no split
     screen: the host shows the view of player 2 on its own screen and
     sends the view of player 1 to the other side, both in full size.
   - The host sends the sounds as "play sample n", the samples themselves
     are in the data files on both sides.
   - The player that joined sends its controls (up, fire, ...) and the
     host handles them as the keys of player 1.

   Because only one computer runs the game, the two sides can't get out
   of step, whatever the computers and compilers are.

   A picture is sent as the difference with the previous one. The game
   scrolls most of the time, so the previous picture is first moved by
   the distance the view scrolled; what is left to send is the things
   that moved by themselves and the strip that scrolled into view.

   Messages are a type (1 byte), a length (3 bytes) and the data, all
   numbers with the low byte first:

     host to the other side
       H  "TANKARENA" and the version of this protocol
       P  the palette, 256 times red, green, blue (0 .. 63)
       F  a picture: width, height, width and height of the screen it is
	  meant for (2 bytes each), flags, scroll x and y (2 bytes each,
	  signed), then the difference: again and again the number of
	  bytes that are the same and the number of bytes that follow
       S  a sound: sample, volume, pan, frequency (2 bytes)

     the other side to the host
       H  the same hello
       K  a control (PLAYER_UP .. PLAYER_SHIELD) and 1 for pressed, 0 for
	  released

   Everything goes over one TCP connection, nothing here ever waits for
   the network.
*/

#include <tank.h>

#include "net.h"

void ta_store_key(unsigned k);
void play_sound_direct(int sample, int vol, int pan, int freq);

#define VERSION 	1
#define DEFAULT_PORT	7777
#define MAX_FRAME	(1024 * 1024)

#define FLAG_KEY	1	/* not a difference, the previous picture is not used */

#define HELLO		"TANKARENA"

static int host = FALSE;	/* this is the host */
static int server = -1, peer = -1, hello_done = FALSE;
static int port = DEFAULT_PORT;
static char address[80] = "";

/****************************** SENDING ************************************/

/* What still has to go out. When the other side or the line is slow this
   fills up, and the host skips pictures until it is empty again.
*/

static unsigned char *out = NULL;
static int out_len = 0, out_max = 0;

static void disconnect(void);

static void flush(void)
{
  int n;

  while (peer >= 0 && out_len > 0)
  {
    n = net_write(peer, out, out_len);

    if (n < 0)
    {
      disconnect();
      return;
    }

    if (n == 0)
      return;

    memmove(out, out + n, out_len - n);
    out_len -= n;
  }
}

static void send_message(int type, const unsigned char *data, int len)
{
  if (peer < 0)
    return;

  if (out_len + len + 4 > out_max)
  {
    out_max = (out_len + len + 4) * 2;
    out = realloc(out, out_max);

    if (out == NULL)
      error("Allocation error in the online game.\n");
  }

  out[out_len] = type;
  out[out_len + 1] = len, out[out_len + 2] = len >> 8, out[out_len + 3] = len >> 16;

  if (len > 0)
    memcpy(out + out_len + 4, data, len);

  out_len += len + 4;

  flush();
}

static void send_hello(void)
{
  unsigned char msg[16];

  memcpy(msg, HELLO, 9);
  msg[9] = VERSION;

  send_message('H', msg, 10);
}

/****************************** RECEIVING **********************************/

static unsigned char *in = NULL;
static int in_len = 0, in_max = 0;

static void handle_message(int type, unsigned char *data, int len);

static void receive(void)
{
  int n, len, used;

  while (peer >= 0)
  {
    if (in_len + 65536 > in_max)
    {
      in_max = in_max == 0? 2 * 65536:in_max * 2;

      if (in_max > 4 * MAX_FRAME)
      {
	disconnect();
	return;
      }

      in = realloc(in, in_max);

      if (in == NULL)
	error("Allocation error in the online game.\n");
    }

    n = net_recv(peer, in + in_len, in_max - in_len);

    if (n < 0)
    {
      disconnect();
      return;
    }

    if (n == 0)
      break;

    in_len += n;
  }

  for (used = 0; peer >= 0 && in_len - used >= 4; used += len + 4)
  {
    len = in[used + 1] | (in[used + 2] << 8) | (in[used + 3] << 16);

    if (in_len - used < len + 4)
      break;

    handle_message(in[used], in + used + 4, len);
  }

  if (peer >= 0 && used > 0)
  {
    memmove(in, in + used, in_len - used);
    in_len -= used;
  }
}

/****************************** PICTURES ***********************************/

/* The last picture that was sent (host) or received (other side) */

static unsigned char *last = NULL, *work = NULL;
static int last_w = 0, last_h = 0, last_x = 0, last_y = 0;

static int put_number(unsigned char *p, unsigned n)
{
  int l = 0;

  while (n >= 0x80)
  {
    p[l++] = n | 0x80;
    n >>= 7;
  }

  p[l++] = n;

  return(l);
}

static int get_number(const unsigned char *p, const unsigned char *end, unsigned *n)
{
  int l = 0, shift = 0;

  *n = 0;

  while (p + l < end && shift < 35)
  {
    *n |= (unsigned)(p[l] & 0x7f) << shift;
    shift += 7;

    if ((p[l++] & 0x80) == 0)
      return(l);
  }

  return(-1);
}

/* The previous picture, moved by dx, dy. What comes from outside the
   picture is 0.
*/

static void make_reference(unsigned char *ref, int w, int h, int dx, int dy, int key)
{
  int x0, x1, y;

  memset(ref, 0, w * h);

  if (key || last == NULL || abs(dx) >= w || abs(dy) >= h)
    return;

  x0 = dx < 0? -dx:0;
  x1 = dx > 0? w - dx:w;

  for (y = 0; y < h; y++)
    if (y + dy >= 0 && y + dy < h)
      memcpy(ref + y * w + x0, last + (y + dy) * w + x0 + dx, x1 - x0);
}

static void keep(const unsigned char *pic, int w, int h, int x, int y)
{
  if (last == NULL || last_w != w || last_h != h)
  {
    free(last), free(work);
    last = allocate(w * h);
    work = allocate(w * h * 2 + 64);
  }

  memcpy(last, pic, w * h);
  last_w = w, last_h = h, last_x = x, last_y = y;
}

/* Send a picture of w x h, pitch bytes for every line. It is meant for a
   screen of screen_w x screen_h, x and y say where the view is in the
   world (to find out how far it scrolled).
*/

static void send_picture(unsigned char **line, int w, int h, int screen_w, int screen_h, int x, int y)
{
  static unsigned char *ref = NULL, *cur = NULL, *msg = NULL;
  static int size = 0;
  int key, dx, dy, i, j, n, len, same;

  if (peer < 0 || !hello_done || w <= 0 || h <= 0 || w * h > MAX_FRAME)
    return;

  /* The other side is behind, skip this one */

  flush();

  if (out_len > 0)
    return;

  n = w * h;

  if (n > size)
  {
    free(ref), free(cur), free(msg);
    ref = allocate(n), cur = allocate(n), msg = allocate(n * 2 + 64);
    size = n;
  }

  for (j = 0; j < h; j++)
    memcpy(cur + j * w, line[j], w);

  key = last == NULL || last_w != w || last_h != h;
  dx = x - last_x, dy = y - last_y;

  if (abs(dx) > 32000 || abs(dy) > 32000)
    dx = 0, dy = 0;

  make_reference(ref, w, h, dx, dy, key);

  msg[0] = w, msg[1] = w >> 8, msg[2] = h, msg[3] = h >> 8;
  msg[4] = screen_w, msg[5] = screen_w >> 8, msg[6] = screen_h, msg[7] = screen_h >> 8;
  msg[8] = key? FLAG_KEY:0;
  msg[9] = dx, msg[10] = dx >> 8, msg[11] = dy, msg[12] = dy >> 8;
  len = 13;

  for (i = 0; i < n; )
  {
    for (same = i; same < n && cur[same] == ref[same]; same++);

    len += put_number(msg + len, same - i);
    i = same;

    /* The bytes that differ, two or three equal ones in between are not
       worth a new start */

    for (j = i; j < n; j++)
      if (cur[j] == ref[j] && (j + 3 >= n || (cur[j + 1] == ref[j + 1] && cur[j + 2] == ref[j + 2] && cur[j + 3] == ref[j + 3])))
	break;

    len += put_number(msg + len, j - i);

    for (; i < j; i++)
      msg[len++] = cur[i] ^ ref[i];
  }

  keep(cur, w, h, x, y);

  send_message('F', msg, len);
}

static void send_palette(void)
{
  static PALETTE sent;
  static int first = TRUE;
  unsigned char msg[768];
  PALETTE p;
  int i;

  if (peer < 0 || !hello_done)
    return;

  get_palette(p);

  for (i = 0; i < 256; i++)
    msg[i * 3] = p[i].r, msg[i * 3 + 1] = p[i].g, msg[i * 3 + 2] = p[i].b;

  if (first || last == NULL || memcmp(sent, p, sizeof(PALETTE)) != 0)
  {
    memcpy(sent, p, sizeof(PALETTE));
    first = FALSE;

    send_message('P', msg, 768);
  }
}

/* Show a picture that was received */

static void show_picture(unsigned char *data, int len)
{
  static unsigned char *ref = NULL;
  static int size = 0;
  int w, h, screen_w, screen_h, key, dx, dy, n, i, l, x0, y0, y;
  unsigned char *p, *end = data + len;
  unsigned run;

  if (len < 13) return;

  w = data[0] | (data[1] << 8), h = data[2] | (data[3] << 8);
  screen_w = data[4] | (data[5] << 8), screen_h = data[6] | (data[7] << 8);
  key = data[8] & FLAG_KEY;
  dx = (short)(data[9] | (data[10] << 8)), dy = (short)(data[11] | (data[12] << 8));

  n = w * h;

  if (w <= 0 || h <= 0 || n > MAX_FRAME || screen_w < w || screen_h < h || screen_w > 2048 || screen_h > 2048)
    return;

  if (!key && (last == NULL || last_w != w || last_h != h))
    return;

  if (n > size)
  {
    free(ref);
    ref = allocate(n);
    size = n;
  }

  make_reference(ref, w, h, dx, dy, key);

  for (p = data + 13, i = 0; i < n && p < end; )
  {
    if ((l = get_number(p, end, &run)) < 0 || run > (unsigned)(n - i)) return;
    p += l, i += run;

    if (i >= n) break;

    if ((l = get_number(p, end, &run)) < 0 || run > (unsigned)(n - i) || run > (unsigned)(end - p - l)) return;
    p += l;

    for (; run > 0; run--, i++, p++)
      ref[i] ^= *p;
  }

  keep(ref, w, h, 0, 0);

  if (screen->w != screen_w || screen->h != screen_h)
    set_gfx_mode(GFX_AUTODETECT, screen_w, screen_h, 0, 0);

  if (w != screen_w || h != screen_h)
    clear(screen);

  x0 = (screen_w - w) / 2, y0 = (screen_h - h) / 2;

  for (y = 0; y < h; y++)
    memcpy(screen->line[y0 + y] + x0, ref + y * w, w);
}

/****************************** MESSAGES ***********************************/

static unsigned held = 0;	/* the controls the other side holds down */

static void release_controls(void)
{
  int i;

  for (i = PLAYER_UP; i <= PLAYER_SHIELD; i++)
    if ((held & (1 << i)) && keys[0][i] != 0)
      ta_store_key(keys[0][i] | 0x80);

  held = 0;
}

static void disconnect(void)
{
  if (peer >= 0)
  {
    net_close(peer);
    peer = -1;

    if (host)
    {
      release_controls();
      printf("Online game: the other player left.\n");
    }
  }

  hello_done = FALSE;
  in_len = 0, out_len = 0;

  free(last);
  last = NULL;
}

static void handle_message(int type, unsigned char *data, int len)
{
  PALETTE p;
  int i;

  if (!hello_done)
  {
    if (type != 'H' || len < 10 || memcmp(data, HELLO, 9) != 0 || data[9] != VERSION)
    {
      if (!host)
	error("The host runs another version of Tank Arena.\n");

      disconnect();
      return;
    }

    hello_done = TRUE;

    if (host)
      printf("Online game: the other player joined.\n");

    return;
  }

  if (host)
  {
    /* A control of the other player becomes a key of player 1 */

    if (type == 'K' && len >= 2 && data[0] <= PLAYER_SHIELD && keys[0][data[0]] != 0)
    {
      if (data[1] && !(held & (1 << data[0])))
      {
	held |= 1 << data[0];
	ta_store_key(keys[0][data[0]]);
      }
      else if (!data[1] && (held & (1 << data[0])))
      {
	held &= ~(1 << data[0]);
	ta_store_key(keys[0][data[0]] | 0x80);
      }
    }
  }
  else switch (type)
  {
    case 'P':
     if (len >= 768)
     {
       for (i = 0; i < 256; i++)
	 p[i].r = data[i * 3] & 63, p[i].g = data[i * 3 + 1] & 63, p[i].b = data[i * 3 + 2] & 63;

       set_palette(p);
     }
     break;

    case 'F':
     show_picture(data, len);
     break;

    case 'S':
     if (len >= 5)
       play_sound_direct(data[0], data[1], data[2], data[3] | (data[4] << 8));
     break;
  }
}

/****************************** HOST ***************************************/

static double view_time = 0;	/* when the last view of a player was sent */

/* option: nothing or a port number */

void ta_online_host(const char *option)
{
  char ip[40];

  if (option != NULL && atoi(option) > 0)
    port = atoi(option);

  server = net_listen(port, 1, &port);

  if (server < 0)
  {
    printf("Online game: unable to listen on port %d.\n\n", port);
    return;
  }

  host = TRUE;

  net_address(ip, sizeof(ip));
  snprintf(address, sizeof(address), "%s:%d", ip[0] == 0? "localhost":ip, port);

  printf("Online game: waiting for the other player on port %d.\n"
	 "On your own network the address to join is %s.\n\n", port, address);
}

/* A line for the main menu, NULL when this is not a host */

const char *ta_online_status(void)
{
  static char str[80];

  if (!host)
    return(NULL);

  if (peer >= 0 && hello_done)
    return("ONLINE GAME: THE OTHER PLAYER IS CONNECTED");

  snprintf(str, sizeof(str), "ONLINE GAME: WAITING ON PORT %d", port);

  return(str);
}

/* The other player is there: no split screen, everybody gets a full view */

int ta_online_connected(void)
{
  return(host && peer >= 0 && hello_done);
}

void ta_online_poll(void)
{
  int fd;

  if (host)
    while ((fd = net_accept(server)) >= 0)
    {
      /* There is only room for one */

      if (peer >= 0)
      {
	net_close(fd);
	continue;
      }

      peer = fd;
      hello_done = FALSE;
      in_len = 0, out_len = 0;

      send_hello();
    }

  if (peer >= 0)
  {
    receive();
    flush();
  }
}

/* The view of player 1 in a two player game, called for every picture
   the game makes. x, y is the position of the view in the world.
*/

void ta_online_view(BITMAP *b, int w, int h, int x, int y)
{
  if (!ta_online_connected())
    return;

  view_time = net_time();

  send_palette();
  send_picture(b->line, w, h, res_x, res_y, x, y);
}

/* The screen of the host, called whenever it is shown. It is sent when
   the game is not sending views: in the menus, while selecting tanks and
   in a one player game.
*/

void ta_online_screen(BITMAP *b, int w, int h)
{
  static double sent = 0;
  double now;

  if (!ta_online_connected())
    return;

  now = net_time();

  if (now - view_time < 0.25 || now - sent < 0.03)
    return;

  sent = now;

  send_palette();
  send_picture(b->line, w, h, w, h, 0, 0);
}

/* A sound for the other player */

void ta_online_sound(int sample, int vol, int pan, int freq)
{
  unsigned char msg[5];

  if (!ta_online_connected())
    return;

  msg[0] = sample, msg[1] = vol, msg[2] = pan, msg[3] = freq, msg[4] = freq >> 8;

  send_message('S', msg, 5);
}

/****************************** THE OTHER SIDE *****************************/

/* Join the game of a host: show what it sends and send the controls.
   Never returns. option: the name or address of the host, with :port
   behind it if that is not the default.
*/

void ta_online_join(const char *option)
{
  char name[80], *colon;
  unsigned char msg[2];
  unsigned k;
  int i;

  snprintf(name, sizeof(name), "%s", option);

  /* a port, but not the colons of an IPv6 address */

  if ((colon = strrchr(name, ':')) != NULL && strchr(name, ':') == colon)
  {
    *colon = 0;
    if (atoi(colon + 1) > 0) port = atoi(colon + 1);
  }

  printf("Online game: connecting to %s, port %d...\n", name, port);

  peer = net_connect(name, port);

  if (peer < 0)
    error("Unable to connect to %s, port %d.\n", name, port);

  printf("Connected. Your keys are those of player 2 (see -SETUP), ESC leaves the game.\n\n");

  send_hello();

  for (;;)
  {
    receive();

    if (peer < 0)
      error("The connection with the host is lost.\n");

    for (k = scan_key(); k != 0xffff; k = scan_key())
    {
      if (k == RKEY_ESC)
      {
	disconnect();
	exit(0);
      }

      /* This side plays with the keys of player 2: the arrows etc. */

      for (i = PLAYER_UP; i <= PLAYER_SHIELD; i++)
	if ((k & 0xff7f) == keys[1][i] && keys[1][i] != 0)
	{
	  msg[0] = i, msg[1] = (k & 0x80) == 0;
	  send_message('K', msg, 2);
	}
    }

    flush();
    ta_idle();
  }
}
