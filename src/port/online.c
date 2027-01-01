/* Tank Arena SDL3 port: playing over the internet.

   One player is the host (option -HOST): this computer runs the game, as
   always. The other players join (option -JOIN=address) with the same
   program, but there it only shows pictures and sends keys:

   - The host sends what the other players have to see. In the menus that
     is the screen of the host. In a game there is no split screen: every
     player gets the view of the own tank, as large as the screen.
   - The host sends the sounds as "play sample n", the samples themselves
     are in the data files on both sides.
   - A player that joined sends its controls (up, fire, ...).

   Every player that joined has a slot: the number of the view (and the
   player in the game) it gets. In a two player game the first one that
   joined is player 1 (slot 0), the host is player 2 and the others just
   see the screen of the host. In a deathmatch the host is slot 0 and the
   others get slot 1, 2, ... (see ta_online_start).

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

typedef struct
{ int fd, hello_done, slot;
  unsigned held;			/* the controls it holds down */

  unsigned char *out, *in;		/* what has to go out, what came in */
  int out_len, out_max, in_len, in_max;

  unsigned char *last;			/* the last picture that was sent or received */
  int last_w, last_h, last_x, last_y;

  PALETTE palette;			/* the last palette that was sent */
  int palette_sent;

  double view_time, screen_time;	/* when the last view and screen were sent */
} peertype;

#define MAX_PEERS	(MAX_PLAYERS - 1)

static int host = FALSE;	/* this is the host */
static int server = -1;
static int port = DEFAULT_PORT;
static int joined = FALSE;	/* this is a player that joined a host */
static int deathmatch = FALSE;	/* controls go to the slot, not to the keys of player 1 */
static char address[80] = "";

/* The players that joined. When this is not the host, peer[0] is the host. */

static peertype peer[MAX_PEERS];

#define connected(p)	((p)->fd >= 0 && (p)->hello_done)

/****************************** SENDING ************************************/

/* When the other side or the line is slow, what has to go out piles up,
   and the host skips pictures for that player until it is gone.
*/

static void disconnect(peertype *p);

static void flush(peertype *p)
{
  int n;

  while (p->fd >= 0 && p->out_len > 0)
  {
    n = net_write(p->fd, p->out, p->out_len);

    if (n < 0)
    {
      disconnect(p);
      return;
    }

    if (n == 0)
      return;

    memmove(p->out, p->out + n, p->out_len - n);
    p->out_len -= n;
  }
}

static void send_message(peertype *p, int type, const unsigned char *data, int len)
{
  if (p->fd < 0)
    return;

  if (p->out_len + len + 4 > p->out_max)
  {
    p->out_max = (p->out_len + len + 4) * 2;
    p->out = realloc(p->out, p->out_max);

    if (p->out == NULL)
      error("Allocation error in the online game.\n");
  }

  p->out[p->out_len] = type;
  p->out[p->out_len + 1] = len, p->out[p->out_len + 2] = len >> 8, p->out[p->out_len + 3] = len >> 16;

  if (len > 0)
    memcpy(p->out + p->out_len + 4, data, len);

  p->out_len += len + 4;

  flush(p);
}

static void send_hello(peertype *p)
{
  unsigned char msg[16];

  memcpy(msg, HELLO, 9);
  msg[9] = VERSION;

  send_message(p, 'H', msg, 10);
}

/****************************** RECEIVING **********************************/

static void handle_message(peertype *p, int type, unsigned char *data, int len);

static void receive(peertype *p)
{
  int n, len, used;

  while (p->fd >= 0)
  {
    if (p->in_len + 65536 > p->in_max)
    {
      p->in_max = p->in_max == 0? 2 * 65536:p->in_max * 2;

      if (p->in_max > 4 * MAX_FRAME)
      {
	disconnect(p);
	return;
      }

      p->in = realloc(p->in, p->in_max);

      if (p->in == NULL)
	error("Allocation error in the online game.\n");
    }

    n = net_recv(p->fd, p->in + p->in_len, p->in_max - p->in_len);

    if (n < 0)
    {
      disconnect(p);
      return;
    }

    if (n == 0)
      break;

    p->in_len += n;
  }

  for (used = 0; p->fd >= 0 && p->in_len - used >= 4; used += len + 4)
  {
    len = p->in[used + 1] | (p->in[used + 2] << 8) | (p->in[used + 3] << 16);

    if (p->in_len - used < len + 4)
      break;

    handle_message(p, p->in[used], p->in + used + 4, len);
  }

  if (p->fd >= 0 && used > 0)
  {
    memmove(p->in, p->in + used, p->in_len - used);
    p->in_len -= used;
  }
}

/****************************** PICTURES ***********************************/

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

static void make_reference(peertype *p, unsigned char *ref, int w, int h, int dx, int dy, int key)
{
  int x0, x1, y;

  memset(ref, 0, w * h);

  if (key || p->last == NULL || abs(dx) >= w || abs(dy) >= h)
    return;

  x0 = dx < 0? -dx:0;
  x1 = dx > 0? w - dx:w;

  for (y = 0; y < h; y++)
    if (y + dy >= 0 && y + dy < h)
      memcpy(ref + y * w + x0, p->last + (y + dy) * w + x0 + dx, x1 - x0);
}

static void keep(peertype *p, const unsigned char *pic, int w, int h, int x, int y)
{
  if (p->last == NULL || p->last_w != w || p->last_h != h)
  {
    free(p->last);
    p->last = allocate(w * h);
  }

  memcpy(p->last, pic, w * h);
  p->last_w = w, p->last_h = h, p->last_x = x, p->last_y = y;
}

/* Send a picture of w x h, pitch bytes for every line. It is meant for a
   screen of screen_w x screen_h, x and y say where the view is in the
   world (to find out how far it scrolled).
*/

static void send_picture(peertype *p, unsigned char **line, int w, int h, int screen_w, int screen_h, int x, int y)
{
  static unsigned char *ref = NULL, *cur = NULL, *msg = NULL;
  static int size = 0;
  int key, dx, dy, i, j, n, len, same;

  if (!connected(p) || w <= 0 || h <= 0 || w * h > MAX_FRAME)
    return;

  /* The other side is behind, skip this one */

  flush(p);

  if (p->fd < 0 || p->out_len > 0)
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

  key = p->last == NULL || p->last_w != w || p->last_h != h;
  dx = x - p->last_x, dy = y - p->last_y;

  if (abs(dx) > 32000 || abs(dy) > 32000)
    dx = 0, dy = 0;

  make_reference(p, ref, w, h, dx, dy, key);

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

  keep(p, cur, w, h, x, y);

  send_message(p, 'F', msg, len);
}

static void send_palette(peertype *p)
{
  unsigned char msg[768];
  PALETTE pal;
  int i;

  if (!connected(p))
    return;

  get_palette(pal);

  if (!p->palette_sent || memcmp(p->palette, pal, sizeof(PALETTE)) != 0)
  {
    for (i = 0; i < 256; i++)
      msg[i * 3] = pal[i].r, msg[i * 3 + 1] = pal[i].g, msg[i * 3 + 2] = pal[i].b;

    memcpy(p->palette, pal, sizeof(PALETTE));
    p->palette_sent = TRUE;

    send_message(p, 'P', msg, 768);
  }
}

/* Show a picture that was received */

static void show_picture(peertype *q, unsigned char *data, int len)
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

  if (!key && (q->last == NULL || q->last_w != w || q->last_h != h))
    return;

  if (n > size)
  {
    free(ref);
    ref = allocate(n);
    size = n;
  }

  make_reference(q, ref, w, h, dx, dy, key);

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

  keep(q, ref, w, h, 0, 0);

  if (screen->w != screen_w || screen->h != screen_h)
    set_gfx_mode(GFX_AUTODETECT, screen_w, screen_h, 0, 0);

  if (w != screen_w || h != screen_h)
    clear(screen);

  x0 = (screen_w - w) / 2, y0 = (screen_h - h) / 2;

  for (y = 0; y < h; y++)
    memcpy(screen->line[y0 + y] + x0, ref + y * w, w);
}

/****************************** MESSAGES ***********************************/

/* Who presses the keys of player 1 when there is no deathmatch: the first
   player that joined.
*/

static peertype *first_peer(void)
{
  int i;

  for (i = 0; i < MAX_PEERS; i++)
    if (connected(&peer[i]))
      return(&peer[i]);

  return(NULL);
}

static void control(peertype *p, int c, int down)
{
  if (deathmatch)
  {
    if (p->slot > 0)
      set_control_later(p->slot, c, down);
  }
  else if (p == first_peer() && keys[0][c] != 0)
    ta_store_key(down? keys[0][c]:(keys[0][c] | 0x80));
}

static void release_controls(peertype *p)
{
  int i;

  for (i = PLAYER_UP; i <= PLAYER_SHIELD; i++)
    if (p->held & (1 << i))
      control(p, i, FALSE);

  p->held = 0;
}

static void disconnect(peertype *p)
{
  if (p->fd >= 0)
  {
    if (host)
    {
      release_controls(p);
      printf("Online game: a player left.\n");
    }

    net_close(p->fd);
  }

  free(p->last);

  p->fd = -1, p->hello_done = FALSE, p->slot = -1, p->held = 0;
  p->in_len = 0, p->out_len = 0;
  p->last = NULL, p->palette_sent = FALSE;
}

static void handle_message(peertype *p, int type, unsigned char *data, int len)
{
  PALETTE pal;
  int i;

  if (!p->hello_done)
  {
    if (type != 'H' || len < 10 || memcmp(data, HELLO, 9) != 0 || data[9] != VERSION)
    {
      if (!host)
	error("The host runs another version of Tank Arena.\n");

      disconnect(p);
      return;
    }

    p->hello_done = TRUE;

    if (host)
      printf("Online game: a player joined.\n");

    return;
  }

  if (host)
  {
    if (type == 'K' && len >= 2 && data[0] <= PLAYER_SHIELD)
    {
      if (data[1] && !(p->held & (1 << data[0])))
      {
	p->held |= 1 << data[0];
	control(p, data[0], TRUE);
      }
      else if (!data[1] && (p->held & (1 << data[0])))
      {
	p->held &= ~(1 << data[0]);
	control(p, data[0], FALSE);
      }
    }
  }
  else switch (type)
  {
    case 'P':
     if (len >= 768)
     {
       for (i = 0; i < 256; i++)
	 pal[i].r = data[i * 3] & 63, pal[i].g = data[i * 3 + 1] & 63, pal[i].b = data[i * 3 + 2] & 63;

       set_palette(pal);
     }
     break;

    case 'F':
     show_picture(p, data, len);
     break;

    case 'S':
     if (len >= 5)
       play_sound_direct(data[0], data[1], data[2], data[3] | (data[4] << 8));
     break;
  }
}

/****************************** HOST ***************************************/

static void no_peers(void)
{
  int i;

  for (i = 0; i < MAX_PEERS; i++)
  {
    memset(&peer[i], 0, sizeof(peertype));
    peer[i].fd = -1, peer[i].slot = -1;
  }
}

/* option: nothing or a port number */

int ta_online_host(const char *option)
{
  char ip[40];

  if (host)
    return(TRUE);

  no_peers();

  if (option != NULL && atoi(option) > 0)
    port = atoi(option);

  server = net_listen(port, 1, &port);

  if (server < 0)
  {
    printf("Online game: unable to listen on port %d.\n\n", port);
    return(FALSE);
  }

  host = TRUE;

  net_address(ip, sizeof(ip));
  snprintf(address, sizeof(address), "%s:%d", ip[0] == 0? "localhost":ip, port);

  printf("Online game: waiting for other players on port %d.\n"
	 "On your own network the address to join is %s.\n\n", port, address);

  return(TRUE);
}

/* Stop being a host: everybody that joined is disconnected */

void ta_online_unhost(void)
{
  int i;

  if (!host)
    return;

  for (i = 0; i < MAX_PEERS; i++)
    disconnect(&peer[i]);

  net_close(server);
  server = -1, host = FALSE, deathmatch = FALSE;

  printf("Online game: stopped.\n");
}

int ta_online_hosting(void)
{
  return(host);
}

/* The address of this host on its own network, with the port */

const char *ta_online_address(void)
{
  return(host? address : NULL);
}

/* The number of players that joined */

int ta_online_connected(void)
{
  int i, n = 0;

  if (host)
    for (i = 0; i < MAX_PEERS; i++)
      if (connected(&peer[i]))
	n++;

  return(n);
}

/* A line for the main menu, NULL when this is not a host */

const char *ta_online_status(void)
{
  static char str[80];
  int n = ta_online_connected();

  if (!host)
    return(NULL);

  if (n == 0)
    snprintf(str, sizeof(str), "ONLINE GAME: WAITING ON PORT %d", port);
  else
    snprintf(str, sizeof(str), "ONLINE GAME: %d PLAYER%s JOINED", n, n == 1? "":"S");

  return(str);
}

/* A game starts: give the players that are connected now their slot.
   Returns the number of players that got one.

   In a deathmatch the host is slot 0 and the others get 1, 2, ... and
   their controls go straight to their slot. Otherwise the first one is
   player 1 (slot 0) and its controls are the keys of player 1.
*/

int ta_online_start(int dm)
{
  int i, n = 0;

  for (i = 0; i < MAX_PEERS; i++)
    release_controls(&peer[i]);

  deathmatch = dm;

  for (i = 0; i < MAX_PEERS; i++)
  {
    peer[i].slot = -1;

    if (host && connected(&peer[i]) && (dm || n == 0))
      peer[i].slot = dm? ++n:(n++, 0);
  }

  return(n);
}

void ta_online_stop(void)
{
  ta_online_start(FALSE);
}

void ta_online_poll(void)
{
  int fd, i;

  if (!host && !joined)
    return;

  if (host)
    while ((fd = net_accept(server)) >= 0)
    {
      for (i = 0; i < MAX_PEERS && peer[i].fd >= 0; i++);

      if (i == MAX_PEERS)
      {
	net_close(fd);
	continue;
      }

      disconnect(&peer[i]);
      peer[i].fd = fd;

      send_hello(&peer[i]);
    }

  for (i = 0; i < MAX_PEERS; i++)
    if (peer[i].fd >= 0)
    {
      receive(&peer[i]);
      flush(&peer[i]);
    }
}

/* The view of the player in a slot, called for every picture the game
   makes. x, y is the position of the view in the world.
*/

void ta_online_view(int slot, BITMAP *b, int w, int h, int x, int y)
{
  int i;

  for (i = 0; i < MAX_PEERS; i++)
    if (host && connected(&peer[i]) && peer[i].slot == slot)
    {
      peer[i].view_time = net_time();

      send_palette(&peer[i]);
      send_picture(&peer[i], b->line, w, h, res_x, res_y, x, y);
    }
}

/* The screen of the host, called whenever it is shown. It goes to the
   players that don't get a view at the moment: everybody in the menus
   and while selecting tanks, and those without a slot during a game.
*/

void ta_online_screen(BITMAP *b, int w, int h)
{
  double now;
  int i;

  if (!host)
    return;

  now = net_time();

  for (i = 0; i < MAX_PEERS; i++)
    if (connected(&peer[i]) && now - peer[i].view_time >= 0.25 && now - peer[i].screen_time >= 0.03)
    {
      peer[i].screen_time = now;

      send_palette(&peer[i]);
      send_picture(&peer[i], b->line, w, h, w, h, 0, 0);
    }
}

/* A sound for the player in a slot, slot -1 is everybody */

void ta_online_sound(int slot, int sample, int vol, int pan, int freq)
{
  unsigned char msg[5];
  int i;

  msg[0] = sample, msg[1] = vol, msg[2] = pan, msg[3] = freq, msg[4] = freq >> 8;

  for (i = 0; i < MAX_PEERS; i++)
    if (host && connected(&peer[i]) && (slot < 0 || peer[i].slot == slot))
      send_message(&peer[i], 'S', msg, 5);
}

/****************************** THE OTHER SIDE *****************************/

/* Join the game of a host: show what it sends and send the controls.
   Never returns. option: the name or address of the host, with :port
   behind it if that is not the default.
*/

int ta_online_join(const char *option)
{
  peertype *p = &peer[0];
  char name[80], *colon;
  unsigned char msg[2];
  unsigned k;
  int i, joined_port = DEFAULT_PORT;

  ta_online_unhost();

  no_peers();

  snprintf(name, sizeof(name), "%s", option);

  /* a port, but not the colons of an IPv6 address */

  if ((colon = strrchr(name, ':')) != NULL && strchr(name, ':') == colon)
  {
    *colon = 0;
    if (atoi(colon + 1) > 0) joined_port = atoi(colon + 1);
  }

  printf("Online game: connecting to %s, port %d...\n", name, joined_port);

  p->fd = net_connect(name, joined_port);

  if (p->fd < 0)
    return(ONLINE_NO_CONNECTION);

  printf("Connected. Your keys are those of player 2 (see -SETUP), ESC leaves the game.\n\n");

  joined = TRUE;

  send_hello(p);

  for (;;)
  {
    receive(p);

    if (p->fd < 0)
    {
      joined = FALSE;
      return(ONLINE_LOST);
    }

    for (k = scan_key(); k != 0xffff; k = scan_key())
    {
      if (k == RKEY_ESC)
      {
	disconnect(p);
	joined = FALSE;
	return(ONLINE_LEFT);
      }

      /* This side plays with the keys of player 2: the arrows etc. */

      for (i = PLAYER_UP; i <= PLAYER_SHIELD; i++)
	if ((k & 0xff7f) == keys[1][i] && keys[1][i] != 0)
	{
	  msg[0] = i, msg[1] = (k & 0x80) == 0;
	  send_message(p, 'K', msg, 2);
	}
    }

    flush(p);
    ta_idle();
  }
}
