/* Tank Arena SDL3 port: use a phone as a controller.

   With the option -PHONE the game listens on the local network. A phone
   that opens the address shown in the main menu gets a page with a touch
   controller. The page talks to the game over a WebSocket and the game
   turns what it receives into key presses for player 1 or 2, so a phone
   works everywhere the keyboard works.

   Messages from the page (text):

     p0, p1	 this phone is player 1 or player 2
     d<n>, u<n>  control n (PLAYER_UP .. PLAYER_SHIELD) pressed, released
     s<x>,<y>	 position of the stick, both -100 .. 100
     a<x>,<y>	 position of the stick that aims the turret
     D<x>, U<x>  key with scan code x (hex) pressed, released, only for
		 the keys used in the menus

   Everything is done without blocking, ta_phone_poll() is called
   whenever the game handles its events.
*/

#include <tank.h>

#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <sys/socket.h>

void ta_store_key(unsigned k);

extern const char phone_page[];

#define FIRST_PORT	8080
#define MAX_CLIENTS	32

/* A connection that doesn't send its request is closed after 5 seconds,
   a phone that is silent for 10 seconds is gone (the page sends a
   message every 2 seconds). Browsers open connections they never use
   and phones go to sleep without saying goodbye, without this those
   connections would fill up all the places.
*/

#define REQUEST_TIME	5.0
#define SILENT_TIME	10.0
#define BUFFER_SIZE	2048
#define MAX_HELD	16

typedef struct
{ int fd, websocket, player, len, num_held;
  int has_stick, stick_x, stick_y, aim_x, aim_y;
  double last;
  unsigned held[MAX_HELD];
  unsigned char buf[BUFFER_SIZE];
} clienttype;

static int server = -1, port;
static clienttype client[MAX_CLIENTS];
static char address[64] = "";

/* The keys a phone may press apart from the keys of its player */

static const unsigned menu_keys[] = {RKEY_UP, RKEY_DOWN, RKEY_LEFT, RKEY_RIGHT, RKEY_ENTER,
				     RKEY_ESC, RKEY_Y, RKEY_N, RKEY_SPACE, 0};

/****************************** SHA-1 AND BASE64 ***************************/

/* Needed for the answer to the WebSocket handshake */

#define rol(x, n) (((x) << (n)) | ((x) >> (32 - (n))))

static void sha1(const unsigned char *data, size_t len, unsigned char *out)
{
  uint32_t h[5] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0};
  uint32_t w[80], a, b, c, d, e, f, k, t;
  unsigned char block[64];
  size_t total = ((len + 8) / 64 + 1) * 64, pos;
  int i;

  for (pos = 0; pos < total; pos += 64)
  {
    for (i = 0; i < 64; i++)
    {
      size_t n = pos + i;

      if (n < len) block[i] = data[n];
      else if (n == len) block[i] = 0x80;
      else if (n >= total - 8) block[i] = (unsigned char)(((uint64_t)len * 8) >> ((total - 1 - n) * 8));
      else block[i] = 0;
    }

    for (i = 0; i < 16; i++)
      w[i] = ((uint32_t)block[i * 4] << 24) | (block[i * 4 + 1] << 16) | (block[i * 4 + 2] << 8) | block[i * 4 + 3];

    for (; i < 80; i++)
      w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);

    a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];

    for (i = 0; i < 80; i++)
    {
      if (i < 20) f = (b & c) | (~b & d), k = 0x5a827999;
      else if (i < 40) f = b ^ c ^ d, k = 0x6ed9eba1;
      else if (i < 60) f = (b & c) | (b & d) | (c & d), k = 0x8f1bbcdc;
      else f = b ^ c ^ d, k = 0xca62c1d6;

      t = rol(a, 5) + f + e + k + w[i];
      e = d, d = c, c = rol(b, 30), b = a, a = t;
    }

    h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e;
  }

  for (i = 0; i < 20; i++)
    out[i] = h[i / 4] >> ((3 - i % 4) * 8);
}

static void base64(const unsigned char *in, int len, char *out)
{
  static const char tab[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  int i, v;

  for (i = 0; i < len; i += 3)
  {
    v = in[i] << 16;
    if (i + 1 < len) v |= in[i + 1] << 8;
    if (i + 2 < len) v |= in[i + 2];

    *out++ = tab[(v >> 18) & 63];
    *out++ = tab[(v >> 12) & 63];
    *out++ = i + 1 < len? tab[(v >> 6) & 63]:'=';
    *out++ = i + 2 < len? tab[v & 63]:'=';
  }

  *out = 0;
}

/****************************** CLIENTS ************************************/

static double now(void)
{
  struct timespec t;

  clock_gettime(CLOCK_MONOTONIC, &t);

  return(t.tv_sec + t.tv_nsec / 1e9);
}

static void send_all(int fd, const char *data, size_t len)
{
  ssize_t n;
  int tries = 0;

  while (len > 0 && tries < 200)
  {
    n = send(fd, data, len, 0);

    if (n > 0)
      data += n, len -= n;
    else if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR))
    {
      tries++;
      usleep(1000);
    }
    else break;
  }
}

static void release_keys(clienttype *c)
{
  for (; c->num_held > 0; c->num_held--)
    ta_store_key(c->held[c->num_held - 1] | 0x80);
}

static void close_client(clienttype *c)
{
  release_keys(c);
  close(c->fd);
  c->fd = -1;
}

static void press(clienttype *c, unsigned k)
{
  int i;

  if (k == 0) return;

  for (i = 0; i < c->num_held; i++)
    if (c->held[i] == k)
      return;

  if (c->num_held < MAX_HELD)
  {
    c->held[c->num_held++] = k;
    ta_store_key(k);
  }
}

static void release(clienttype *c, unsigned k)
{
  int i;

  for (i = 0; i < c->num_held; i++)
    if (c->held[i] == k)
    {
      c->held[i] = c->held[--c->num_held];
      ta_store_key(k | 0x80);
      return;
    }
}

static void phone_message(clienttype *c, const char *msg)
{
  unsigned k;
  int i, p;

  switch (msg[0])
  {
    case 'p':
     if (msg[1] == '0' || msg[1] == '1')
     {
       release_keys(c);
       c->player = msg[1] - '0';
     }
     break;

    case 'd':
    case 'u':
     i = atoi(msg + 1);

     if (i >= PLAYER_UP && i <= PLAYER_SHIELD && isdigit((unsigned char)msg[1]))
     {
       /* The one player game is played with the keys of player 2, there
	  a phone works whichever player it has selected */

       p = game.mode == SINGLE? 1:c->player;

       if (msg[0] == 'd')
	 press(c, keys[p][i]);
       else
       { release(c, keys[0][i]);
	 release(c, keys[1][i]);
       }
     }
     break;

    case 's':
     if (sscanf(msg + 1, "%d,%d", &i, &p) == 2 && abs(i) <= 100 && abs(p) <= 100)
       c->has_stick = TRUE, c->stick_x = i, c->stick_y = p;
     break;

    case 'a':
     if (sscanf(msg + 1, "%d,%d", &i, &p) == 2 && abs(i) <= 100 && abs(p) <= 100)
       c->aim_x = i, c->aim_y = p;
     break;

    case 'D':
    case 'U':
     k = strtoul(msg + 1, NULL, 16);

     for (i = 0; menu_keys[i] != 0; i++)
       if (menu_keys[i] == k)
       {
	 if (msg[0] == 'D')
	   press(c, k);
	 else
	   release(c, k);
       }
     break;
  }
}

/* Find a header in the request, the value is copied without spaces */

static int header(const char *request, const char *name, char *value, size_t size)
{
  const char *p = request, *e;
  size_t l = strlen(name), n;

  while ((p = strchr(p, '\n')) != NULL)
  {
    p++;

    if (strncasecmp(p, name, l) == 0 && p[l] == ':')
    {
      for (p += l + 1; *p == ' '; p++);
      for (e = p; *e != 0 && *e != '\r' && *e != '\n'; e++);

      n = e - p;
      if (n >= size) n = size - 1;

      memcpy(value, p, n);
      value[n] = 0;

      return(TRUE);
    }
  }

  return(FALSE);
}

/* The first thing a client sends is a HTTP request: for the page or for
   the WebSocket.
*/

static void http_request(clienttype *c)
{
  static const char guid[] = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
  char key[128], accept[64], reply[512];
  unsigned char hash[20];
  const char *request = (const char *)c->buf;

  if (header(request, "Sec-WebSocket-Key", key, sizeof(key) - sizeof(guid)))
  {
    strcat(key, guid);
    sha1((unsigned char *)key, strlen(key), hash);
    base64(hash, 20, accept);

    snprintf(reply, sizeof(reply),
	     "HTTP/1.1 101 Switching Protocols\r\n"
	     "Upgrade: websocket\r\n"
	     "Connection: Upgrade\r\n"
	     "Sec-WebSocket-Accept: %s\r\n\r\n", accept);

    send_all(c->fd, reply, strlen(reply));

    c->websocket = TRUE;
    c->len = 0;
  }
  else
  {
    if (strncmp(request, "GET / ", 6) == 0 || strncmp(request, "GET /?", 6) == 0)
    {
      snprintf(reply, sizeof(reply),
	       "HTTP/1.1 200 OK\r\n"
	       "Content-Type: text/html; charset=utf-8\r\n"
	       "Content-Length: %d\r\n"
	       "Cache-Control: no-store\r\n"
	       "Connection: close\r\n\r\n", (int)strlen(phone_page));

      send_all(c->fd, reply, strlen(reply));
      send_all(c->fd, phone_page, strlen(phone_page));
    }
    else
    {
      snprintf(reply, sizeof(reply), "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
      send_all(c->fd, reply, strlen(reply));
    }

    close_client(c);
  }
}

/* Handle the complete WebSocket frames in the buffer. Frames from a
   browser are always masked, the messages of the page are short.
*/

static void websocket_frames(clienttype *c)
{
  unsigned char *p, *mask, pong[2];
  char text[32];
  int opcode, len, i, used;

  for (;;)
  {
    p = c->buf;

    if (c->len < 2)
      return;

    opcode = p[0] & 0x0f;
    len = p[1] & 0x7f;

    if ((p[1] & 0x80) == 0 || len > 125)
    {
      close_client(c);
      return;
    }

    used = 2 + 4 + len;

    if (c->len < used)
      return;

    mask = p + 2;

    if (opcode == 1)
    {
      for (i = 0; i < len && i < (int)sizeof(text) - 1; i++)
	text[i] = p[6 + i] ^ mask[i & 3];

      text[i] = 0;

      phone_message(c, text);
    }
    else if (opcode == 8)
    {
      close_client(c);
      return;
    }
    else if (opcode == 9 && len == 0)
    {
      pong[0] = 0x8a, pong[1] = 0;
      send_all(c->fd, (char *)pong, 2);
    }

    memmove(c->buf, c->buf + used, c->len - used);
    c->len -= used;
  }
}

static void read_client(clienttype *c)
{
  ssize_t n;

  for (;;)
  {
    if (c->len >= BUFFER_SIZE - 1)
    {
      close_client(c);
      return;
    }

    n = recv(c->fd, c->buf + c->len, BUFFER_SIZE - 1 - c->len, 0);

    if (n == 0 || (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR))
    {
      close_client(c);
      return;
    }

    if (n < 0)
      return;

    c->last = now();
    c->len += n;
    c->buf[c->len] = 0;

    if (c->websocket)
      websocket_frames(c);
    else if (strstr((char *)c->buf, "\r\n\r\n") != NULL)
      http_request(c);

    if (c->fd < 0)
      return;
  }
}

/****************************** SERVER *************************************/

static void no_blocking(int fd)
{
  int one = 1;

  fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
  setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));

#ifdef SO_NOSIGPIPE
  setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
#endif
}

/* The address of this computer on the local network */

static void find_address(void)
{
  struct ifaddrs *list, *a;
  char ip[32] = "";

  if (getifaddrs(&list) == 0)
  {
    for (a = list; a != NULL; a = a->ifa_next)
      if (a->ifa_addr != NULL && a->ifa_addr->sa_family == AF_INET &&
	  (a->ifa_flags & IFF_UP) && !(a->ifa_flags & IFF_LOOPBACK))
      {
	/* Take the first one, but prefer a 192.168 or 10 address */

	const char *s = inet_ntoa(((struct sockaddr_in *)a->ifa_addr)->sin_addr);

	if (ip[0] == 0 || strncmp(s, "192.168.", 8) == 0 || strncmp(s, "10.", 3) == 0)
	  snprintf(ip, sizeof(ip), "%s", s);
      }

    freeifaddrs(list);
  }

  snprintf(address, sizeof(address), "%s:%d", ip[0] == 0? "localhost":ip, port);
}

void ta_phone_start(void)
{
  struct sockaddr_in addr;
  int one = 1, i;

  for (i = 0; i < MAX_CLIENTS; i++)
    client[i].fd = -1;

  server = socket(AF_INET, SOCK_STREAM, 0);
  if (server < 0) return;

  setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));

  for (port = FIRST_PORT; port < FIRST_PORT + 10; port++)
  {
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

    if (bind(server, (struct sockaddr *)&addr, sizeof(addr)) == 0 && listen(server, 32) == 0)
    {
      no_blocking(server);
      find_address();

      printf("Phone controller: open http://%s on a phone that is on the same network.\n\n", address);

      return;
    }
  }

  printf("Phone controller: unable to listen on the network.\n\n");

  close(server);
  server = -1;
}

/* The address to open on the phone, NULL when the phone controller is
   not in use.
*/

const char *ta_phone_address(void)
{
  return(server < 0? NULL:address);
}

/* The stick of the phone of a player, FALSE if this player has no phone.
   In the one player game every phone is the player.
*/

int ta_phone_stick(int player, int *x, int *y)
{
  int i, found = FALSE;

  *x = 0, *y = 0;

  for (i = 0; i < MAX_CLIENTS; i++)
    if (server >= 0 && client[i].fd >= 0 && client[i].websocket && client[i].has_stick &&
	(game.mode == SINGLE? player == 1:client[i].player == player))
    {
      found = TRUE;

      if (client[i].stick_x != 0 || client[i].stick_y != 0)
      {
	*x = client[i].stick_x, *y = client[i].stick_y;
	break;
      }
    }

  return(found);
}

/* The stick that aims the turret, FALSE if it is not in use */

int ta_phone_aim(int player, int *x, int *y)
{
  int i;

  for (i = 0; i < MAX_CLIENTS; i++)
    if (server >= 0 && client[i].fd >= 0 && client[i].websocket &&
	(client[i].aim_x != 0 || client[i].aim_y != 0) &&
	(game.mode == SINGLE? player == 1:client[i].player == player))
    {
      *x = client[i].aim_x, *y = client[i].aim_y;
      return(TRUE);
    }

  return(FALSE);
}

void ta_phone_poll(void)
{
  int fd, i;

  if (server < 0)
    return;

  /* Remove the connections that have gone silent */

  for (i = 0; i < MAX_CLIENTS; i++)
    if (client[i].fd >= 0 && now() - client[i].last > (client[i].websocket? SILENT_TIME:REQUEST_TIME))
      close_client(&client[i]);

  while ((fd = accept(server, NULL, NULL)) >= 0)
  {
    for (i = 0; i < MAX_CLIENTS && client[i].fd >= 0; i++);

    /* All places taken: the oldest connection that is not a controller
       has to go */

    if (i == MAX_CLIENTS)
    {
      int j, oldest = -1;

      for (j = 0; j < MAX_CLIENTS; j++)
	if (!client[j].websocket && (oldest < 0 || client[j].last < client[oldest].last))
	  oldest = j;

      if (oldest >= 0)
      {
	close_client(&client[oldest]);
	i = oldest;
      }
    }

    if (i == MAX_CLIENTS)
    {
      close(fd);
      continue;
    }

    no_blocking(fd);

    memset(&client[i], 0, sizeof(clienttype));
    client[i].fd = fd;
    client[i].player = 1;
    client[i].last = now();
  }

  for (i = 0; i < MAX_CLIENTS; i++)
    if (client[i].fd >= 0)
      read_client(&client[i]);
}
