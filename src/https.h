#ifndef HTTPS_LIB_H
#define HTTPS_LIB_H
#include <stdbool.h>
#include <stdint.h>
#include <openssl/ssl.h>

typedef struct {
   SSL_CTX *ctx;
   SSL *ssl;
} SSL_Init_Result;

SSL_Init_Result init_ssl_conn(int tcp_sockfd, char *ssl_peer_addr, bool trust_ssl_peer);

int https_send(SSL *ssl_conn, char *msg, size_t msglen);

int https_recv(SSL *ssl_conn, char *buf, size_t buflen);

#endif // !HTTPS_LIB_H
