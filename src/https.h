#ifndef HTTPS_LIB_H
#define HTTPS_LIB_H
#include <stdbool.h>
#include <stdint.h>
#include <openssl/ssl.h>

typedef struct {
   SSL_CTX *ctx;
   SSL *ssl;
} SSL_Init_Result;

/*
 * Handles initializing the SSL connection
 *
 * @param tcp_sockfd The connected TCP socket
 * @param ssl_peer_addr The IP address or hostname of the SSL peer
 * @param trust_ssl_peer Indicates if the SSL peer should be verified
 * @return The SSL context and connection if OK; otherwise, NULL and NULL
 */
SSL_Init_Result init_ssl_conn(int tcp_sockfd, char *ssl_peer_addr, bool trust_ssl_peer);

/*
 * Sends HTTP data over SSL. This function will send
 * ALL bytes in msg unless there is an error
 *
 * @param ssl_conn The SSL connection
 * @param msg The HTTP data
 * @param msglen The total number of bytes that msg contains
 * @return The total number of bytes sent if OK; otherwise, -1
 */
int https_send(SSL *ssl_conn, char *msg, size_t msglen);

/*
 * Reads HTTP data over SSL. This function will read ALL
 * bytes sent from the peer unless there is an error
 *
 * @param ssl_conn The SSL connection
 * @param buf The location to put the HTTP data
 * @param buflen The total number of bytes that buf can contain
 * @return The total number of bytes read if OK; otherwise, -1
 */
int https_recv(SSL *ssl_conn, char *buf, size_t buflen);

#endif // !HTTPS_LIB_H
