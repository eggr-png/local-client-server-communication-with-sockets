#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#define BUF_SIZE 1024

// print error and quit
void die(const char *msg) {
  perror(msg);
  exit(1);
}

int main(int argc, char *argv[]) {
  if (argc != 2) {
    fprintf(stderr, "Usage: %s <port>\n", argv[0]);
    return 1;
  }

  struct addrinfo hints, *res;
  memset(&hints, 0, sizeof hints);
  hints.ai_family = AF_INET;       // ipv4
  hints.ai_socktype = SOCK_STREAM; // tcp

  int status = getaddrinfo("localhost", argv[1], &hints, &res);
  if (status != 0) {
    fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(status));
    return 1;
  }

  int sock = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
  if (sock < 0) {
    die("socket");
  }
  if (connect(sock, res->ai_addr, res->ai_addrlen) < 0) {
    die("connect");
  }
  freeaddrinfo(res);
  printf("Connected! Type messages. Ctrl+D to quit.\n");

  int stdin_open = 1;
  char buf[BUF_SIZE];

  while (1) {
    fd_set readfds;
    FD_ZERO(&readfds);
    FD_SET(sock, &readfds);
    if (stdin_open) {
      FD_SET(STDIN_FILENO, &readfds);
    }

    if (select(sock + 1, &readfds, NULL, NULL, NULL) < 0) {
      die("select");
    }

    // keyboard -> server
    if (stdin_open && FD_ISSET(STDIN_FILENO, &readfds)) {
      int n = read(STDIN_FILENO, buf, sizeof buf);
      if (n > 0) {
        if (send(sock, buf, n, 0) < 0) {
          die("send");
        }
      } else {
        shutdown(sock, SHUT_WR);
        stdin_open = 0;
      }
    }

    // server data -> screen
    if (FD_ISSET(sock, &readfds)) {
      int n = recv(sock, buf, sizeof buf, 0);
      if (n <= 0) {
        printf("Server closed the connection.\n");
        break;
      }
      fwrite(buf, 1, n, stdout);
    }
  }

  close(sock);
  return 0;
}
