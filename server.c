#include <arpa/inet.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#define BUF_SIZE 1024

fd_set master; // all sockets listener + clients
int maxfd;     // highest socket number for select
int listener;  // socket that waits for new connections

// print error and quit
void die(const char *msg) {
  perror(msg);
  exit(1);
}

// send msg to every client except sender
void broadcast(const char *msg, int len, int except) {
  for (int fd = 0; fd <= maxfd; fd++) {
    if (FD_ISSET(fd, &master) && fd != listener && fd != except) {
      send(fd, msg, len, 0);
    }
  }
}

int main(int argc, char *argv[]) {
  if (argc != 2) {
    fprintf(stderr, "Usage: %s <port>\n", argv[0]);
    return 1;
  }

  signal(SIGPIPE, SIG_IGN); // dont die when sending to a closed socket

  listener = socket(AF_INET, SOCK_STREAM, 0); // ipv4 tcp
  if (listener < 0) {
    die("socket");
  }

  int yes = 1;
  setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes,
             sizeof yes); // quick restart

  struct sockaddr_in addr;
  memset(&addr, 0, sizeof addr);
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  addr.sin_port = htons(atoi(argv[1]));

  if (bind(listener, (struct sockaddr *)&addr, sizeof addr) < 0) {
    die("bind");
  }
  if (listen(listener, 10) < 0) {
    die("listen");
  }

  FD_ZERO(&master);
  FD_SET(listener, &master);
  maxfd = listener;
  printf("Server listening on port %s\n", argv[1]);

  char buf[BUF_SIZE];
  char msg[BUF_SIZE + 32];

  while (1) {
    fd_set readfds = master; // copy because select change set
    if (select(maxfd + 1, &readfds, NULL, NULL, NULL) < 0) {
      die("select");
    }

    for (int fd = 0; fd <= maxfd; fd++) {
      if (!FD_ISSET(fd, &readfds)) {
        continue;
      }

      // new
      if (fd == listener) {
        struct sockaddr_in ca;
        socklen_t calen = sizeof ca;
        int c = accept(listener, (struct sockaddr *)&ca, &calen);
        if (c < 0) {
          die("accept");
        }
        FD_SET(c, &master);
        if (c > maxfd) {
          maxfd = c;
        }

        char ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &ca.sin_addr, ip, sizeof ip);
        printf("Client %d joined from %s:%d\n", c, ip, ntohs(ca.sin_port));

        int len = snprintf(msg, sizeof msg, "* client %d joined\n", c);
        broadcast(msg, len, c);
        continue;
      }

      // client sent data
      int n = recv(fd, buf, sizeof buf, 0);
      if (n > 0) {
        int len = snprintf(msg, sizeof msg, "[client %d] %.*s", fd, n, buf);
        broadcast(msg, len, fd);
      } else {
        // n == 0 disconnected, n < 0 error
        printf("Client %d left\n", fd);
        shutdown(fd, SHUT_RDWR);
        close(fd);
        FD_CLR(fd, &master);

        int len = snprintf(msg, sizeof msg, "* client %d left\n", fd);
        broadcast(msg, len, -1);
      }
    }
  }
}
