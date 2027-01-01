/* Tank Arena SDL3 port: the network connections of the phone controller.

   Sockets are nearly the same everywhere, but Windows has its own names
   and its own headers. Those headers define a lot of names the game uses
   as well (BITMAP, TRUE, ...), so this file doesn't include anything of
   the game and the rest of the port doesn't include anything of the
   network.

   All connections are non blocking.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "net.h"

#define CONNECT_SECONDS	8	/* how long net_connect waits for an answer */

#ifdef _WIN32

#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <windows.h>

typedef SOCKET sockettype;

#define would_block()	(WSAGetLastError() == WSAEWOULDBLOCK)
#define connecting()	(WSAGetLastError() == WSAEWOULDBLOCK)
#define sleep_a_bit()	Sleep(1)

static int start(void)
{
  static int started = 0;
  WSADATA data;

  if (!started && WSAStartup(MAKEWORD(2, 2), &data) == 0)
    started = 1;

  return(started);
}

static void no_blocking(sockettype s)
{
  u_long on = 1;
  BOOL one = 1;

  ioctlsocket(s, FIONBIO, &on);
  setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof(one));
}

double net_time(void)
{
  return(GetTickCount64() / 1000.0);
}

/* The address of this computer on the local network */

void net_address(char *ip, int size)
{
  IP_ADAPTER_ADDRESSES *list, *a;
  IP_ADAPTER_UNICAST_ADDRESS *u;
  ULONG len = 16 * 1024;
  char str[64];

  ip[0] = 0;

  list = malloc(len);
  if (list == NULL) return;

  if (GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
			   NULL, list, &len) == ERROR_BUFFER_OVERFLOW)
  {
    free(list);

    list = malloc(len);
    if (list == NULL) return;

    if (GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
			     NULL, list, &len) != NO_ERROR)
    {
      free(list);
      return;
    }
  }

  for (a = list; a != NULL; a = a->Next)
    if (a->OperStatus == IfOperStatusUp && a->IfType != IF_TYPE_SOFTWARE_LOOPBACK)
      for (u = a->FirstUnicastAddress; u != NULL; u = u->Next)
	if (u->Address.lpSockaddr->sa_family == AF_INET &&
	    inet_ntop(AF_INET, &((struct sockaddr_in *)u->Address.lpSockaddr)->sin_addr, str, sizeof(str)) != NULL)
	{
	  /* Take the first one, but prefer a 192.168 or 10 address */

	  if (ip[0] == 0 || strncmp(str, "192.168.", 8) == 0 || strncmp(str, "10.", 3) == 0)
	    snprintf(ip, size, "%s", str);
	}

  free(list);
}

#else

#include <stdlib.h>
#include <errno.h>
#include <fcntl.h>
#include <time.h>
#include <unistd.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netdb.h>

typedef int sockettype;

#define INVALID_SOCKET	(-1)
#define closesocket(s)	close(s)
#define would_block()	(errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)
#define connecting()	(errno == EINPROGRESS || errno == EINTR)
#define sleep_a_bit()	usleep(1000)

static int start(void)
{
  return(1);
}

static void no_blocking(sockettype s)
{
  int one = 1;

  fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
  setsockopt(s, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));

#ifdef SO_NOSIGPIPE
  setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
#endif
}

double net_time(void)
{
  struct timespec t;

  clock_gettime(CLOCK_MONOTONIC, &t);

  return(t.tv_sec + t.tv_nsec / 1e9);
}

/* The address of this computer on the local network */

void net_address(char *ip, int size)
{
  struct ifaddrs *list, *a;
  const char *s;

  ip[0] = 0;

  if (getifaddrs(&list) == 0)
  {
    for (a = list; a != NULL; a = a->ifa_next)
      if (a->ifa_addr != NULL && a->ifa_addr->sa_family == AF_INET &&
	  (a->ifa_flags & IFF_UP) && !(a->ifa_flags & IFF_LOOPBACK))
      {
	/* Take the first one, but prefer a 192.168 or 10 address */

	s = inet_ntoa(((struct sockaddr_in *)a->ifa_addr)->sin_addr);

	if (ip[0] == 0 || strncmp(s, "192.168.", 8) == 0 || strncmp(s, "10.", 3) == 0)
	  snprintf(ip, size, "%s", s);
      }

    freeifaddrs(list);
  }
}

#endif

/****************************** THE SAME EVERYWHERE ************************/

/* Listen on the first free port from first_port on, returns the socket
   or -1.
*/

int net_listen(int first_port, int tries, int *port)
{
  struct sockaddr_in addr;
  sockettype s;
  int one = 1;

  if (!start())
    return(-1);

  s = socket(AF_INET, SOCK_STREAM, 0);
  if (s == INVALID_SOCKET) return(-1);

#ifndef _WIN32
  setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
#else
  (void)one;
#endif

  for (*port = first_port; *port < first_port + tries; (*port)++)
  {
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((unsigned short)*port);

    if (bind(s, (struct sockaddr *)&addr, sizeof(addr)) == 0 && listen(s, 32) == 0)
    {
      no_blocking(s);
      return((int)s);
    }
  }

  closesocket(s);

  return(-1);
}

/* A new connection, or -1 when there is none */

int net_accept(int server)
{
  sockettype s = accept((sockettype)server, NULL, NULL);

  if (s == INVALID_SOCKET)
    return(-1);

  no_blocking(s);

  return((int)s);
}

/* Returns the number of bytes received, 0 when there is nothing at the
   moment and -1 when the connection is closed.
*/

int net_recv(int fd, void *buf, int size)
{
  int n = (int)recv((sockettype)fd, buf, size, 0);

  if (n > 0) return(n);
  if (n < 0 && would_block()) return(0);

  return(-1);
}

void net_send(int fd, const char *data, int len)
{
  int tries = 0, n;

  while (len > 0 && tries < 200)
  {
    n = (int)send((sockettype)fd, data, len, 0);

    if (n > 0)
      data += n, len -= n;
    else if (n < 0 && would_block())
    {
      tries++;
      sleep_a_bit();
    }
    else break;
  }
}

/* Send what can be sent right now. Returns the number of bytes that were
   sent (0 when nothing can be sent at the moment) and -1 when the
   connection is closed.
*/

int net_write(int fd, const void *data, int len)
{
  int n = (int)send((sockettype)fd, data, len, 0);

  if (n >= 0) return(n);
  if (would_block()) return(0);

  return(-1);
}

/* Connect to a computer by name or address, returns the socket or -1 */

int net_connect(const char *host, int port)
{
  struct addrinfo hints, *list, *a;
  sockettype s = INVALID_SOCKET;
  char service[16];

  if (!start())
    return(-1);

  memset(&hints, 0, sizeof(hints));
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_STREAM;

  snprintf(service, sizeof(service), "%d", port);

  if (getaddrinfo(host, service, &hints, &list) != 0)
    return(-1);

  for (a = list; a != NULL; a = a->ai_next)
  {
    s = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
    if (s == INVALID_SOCKET) continue;

    /* Not blocking, so an address that doesn't answer costs some seconds
       and not minutes */

    no_blocking(s);

    if (connect(s, a->ai_addr, (int)a->ai_addrlen) == 0)
      break;

    if (connecting())
    {
      fd_set set;
      struct timeval tv;
      int err = 0;
      socklen_t len = sizeof(err);

      FD_ZERO(&set);
      FD_SET(s, &set);
      tv.tv_sec = CONNECT_SECONDS, tv.tv_usec = 0;

      if (select((int)s + 1, NULL, &set, NULL, &tv) > 0
	  && getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&err, &len) == 0 && err == 0)
	break;
    }

    closesocket(s);
    s = INVALID_SOCKET;
  }

  freeaddrinfo(list);

  if (s == INVALID_SOCKET)
    return(-1);

  return((int)s);
}

void net_close(int fd)
{
  closesocket((sockettype)fd);
}
