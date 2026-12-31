/* Tank Arena SDL3 port: the network connections of the phone controller,
   the same on Windows and on everything else. See net.c.
*/

#ifndef TA_NET_H
#define TA_NET_H

int net_listen(int first_port, int tries, int *port);
int net_accept(int server);
int net_recv(int fd, void *buf, int size);
void net_send(int fd, const char *data, int len);
int net_write(int fd, const void *data, int len);
int net_connect(const char *host, int port);
void net_close(int fd);
void net_address(char *ip, int size);
double net_time(void);

#endif
