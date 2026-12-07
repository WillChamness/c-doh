#include <assert.h>
#include <netdb.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <openssl/ssl.h>
#include <openssl/err.h>

#include "http.h"
#include "https.h"
#include "stringslice.h"
#include "dns_proxy.h"

#define DNS_MSG_CAPACITY 512
#define DNS_HEADER_LEN 12
#define HTTP_MSG_CAPACITY (16 * 1024)

static char _http_msg[HTTP_MSG_CAPACITY + 1];
static char _dns_msg[DNS_MSG_CAPACITY + 1];

static int _init_tcp_sockfd(char *server, char *port, bool use_ipv4, bool use_ipv6) {
   int sockfd, conn_err, gai_errno;
   struct addrinfo hints;
   struct addrinfo  *result, *rp;
   struct timeval timeout;

   assert(!(use_ipv4 && use_ipv6));

   // man 3 getaddrinfo
   memset(&hints, 0, sizeof(struct addrinfo));
   if(!use_ipv4 && !use_ipv6)
      hints.ai_family = AF_UNSPEC; // IPv4 or IPv6
   else if(use_ipv4)
      hints.ai_family = AF_INET; // IPv4 only
   else
      hints.ai_family = AF_INET6; // IPv6 only
   hints.ai_socktype = SOCK_STREAM; // TCP
   hints.ai_flags = 0;
   hints.ai_protocol = IPPROTO_TCP;

   gai_errno = getaddrinfo(server, port, &hints, &result);
   if(gai_errno != 0) {
      fprintf(stderr, "Name resolution failed: %s (Errno: %d)\n", gai_strerror(gai_errno), gai_errno);
      return -1; 
   }

   for(rp = result; rp != NULL; rp = rp->ai_next) {
      sockfd = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
      if(sockfd != -1) {
          conn_err = connect(sockfd, rp->ai_addr, rp->ai_addrlen);
         if(conn_err == -1)
            close(sockfd);
         else
            break; // successfully connected
      }
   }

   freeaddrinfo(result);

   if(rp == NULL) {
      fprintf(stderr, "Unable to connect to %s:%s\n", server, port);
      return -1;
   }

   timeout.tv_sec = 3;
   timeout.tv_usec = 0;
   if(setsockopt(sockfd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) < 0) {
      fputs("Unable to set socket send timeout\n", stderr);
      close(sockfd);
      return -1;
   }
   if(setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0) {
      fputs("Unable to set socket recv timeout\n", stderr);
      close(sockfd);
      return -1;
   }
   return sockfd;
}

static int _get_socket_family(int sockfd) {
   struct sockaddr_storage addr;
   socklen_t addrlen;

   addrlen = sizeof(addr);
   memset(&addr, 0, addrlen);

   if(getsockname(sockfd, (struct sockaddr *)&addr, &addrlen) == -1)
      return -1;
   else
      return addr.ss_family;
}


static ParseIntResult _parse_content_length(StrSlice candidate) {
   StrSlice content_length_key = slcsubstr_ignorecase(candidate, "Content-Length:");
   StrSlice content_length_value = strborrow("");

   if(content_length_key.len > 0) { // Content-Length found
      content_length_value = slcdrop(candidate, content_length_key.len);


      while(content_length_value.len > 0) {
         char c = slchead(content_length_value);
         if(c == ' ' || c == '\r' || c == '\n')
            content_length_value = slctail(content_length_value);
         else
            break;
      }
   }

   return slcparse_int(content_length_value);
}

void run_dns_proxy(int udp_sockfd, char *https_server, char *https_port, bool use_ipv4, bool use_ipv6, bool trust_ssl_peer) {
   const int DNS_FLAGS = 0;
   const unsigned int MAX_PORT = 65535;
   int udp_sockfd_family, tcp_sockfd, http_request_length, http_response_body_length, http_bytes_read, http_bytes_written, dns_bytes_read, dns_bytes_written;
   struct sockaddr_in peer_addr_4;
   struct sockaddr_in6 peer_addr_6;
   socklen_t peer_addr_len;
   SSL_Init_Result ssl_result;
   ParseUIntResult parsed_https_port;
   ParseIntResult parsed_response_content_length;
   StrSlice header, body, in, out, next;

   udp_sockfd_family = _get_socket_family(udp_sockfd);
   if(udp_sockfd_family == -1) {
      perror("Unable to get socket family of the UDP socket");
      return;
   }
   if(udp_sockfd_family != AF_INET && udp_sockfd_family != AF_INET6) {
      fprintf(stderr, "Invalid socket type bound to UDP: %d (expected %d or %d)", udp_sockfd_family, AF_INET, AF_INET6);
      return;
   }

   parsed_https_port = slcparse_uint(strborrow(https_port));
   if(!parsed_https_port.ok || parsed_https_port.n > MAX_PORT) {
      fprintf(stderr, "'%s' is not a valid port\n", https_port);
      return;
   }

   while(true) {
      if(udp_sockfd_family == AF_INET) {
         peer_addr_len = sizeof(peer_addr_4);
         memset(&peer_addr_4, 0, peer_addr_len);
         dns_bytes_read = recvfrom(udp_sockfd, _dns_msg, DNS_MSG_CAPACITY, DNS_FLAGS, (struct sockaddr *)&peer_addr_4, &peer_addr_len);
      }
      else {
         peer_addr_len = sizeof(peer_addr_4);
         memset(&peer_addr_6, 0, peer_addr_len);
         dns_bytes_read = recvfrom(udp_sockfd, _dns_msg, DNS_MSG_CAPACITY, DNS_FLAGS, (struct sockaddr *)&peer_addr_6, &peer_addr_len);
      }
      _dns_msg[dns_bytes_read] = '\0';
      if(dns_bytes_read < DNS_HEADER_LEN)
         continue;
      
      tcp_sockfd = _init_tcp_sockfd(https_server, https_port, use_ipv4, use_ipv6);
      if(tcp_sockfd == -1) {
         fputs("Cannot connect to HTTPS server\n", stderr);
         continue;
      }

      ssl_result = init_ssl_conn(tcp_sockfd, https_server, trust_ssl_peer);
      if(ssl_result.ctx == NULL || ssl_result.ssl == NULL) {
         fputs("SSL context or connection is invalid\n", stderr);
         goto done;
      }

      http_request_length = init_http_header(_http_msg, HTTP_MSG_CAPACITY, HTTP_POST, "/dns-query", HTTP_1_1, https_server, (uint16_t)parsed_https_port.n);
      http_request_length += add_http_header(_http_msg, http_request_length, HTTP_MSG_CAPACITY, "Accept", "application/dns-message");
      http_request_length += add_http_header(_http_msg, http_request_length, HTTP_MSG_CAPACITY, "Content-Type", "application/dns-message");
      http_request_length += add_content_length(_http_msg, http_request_length, HTTP_MSG_CAPACITY, dns_bytes_read);
      http_request_length += add_http_body(_http_msg, http_request_length, HTTP_MSG_CAPACITY, _dns_msg, dns_bytes_read);

      if(http_request_length > HTTP_MSG_CAPACITY) {
         fprintf(stderr, "Unable to initialize HTTP request: need %d bytes, max is %d\n", http_request_length, HTTP_MSG_CAPACITY);
         goto free_ssl;
      }

      http_bytes_written = https_send(ssl_result.ssl, _http_msg, http_request_length);
      if(http_bytes_written < 0) {
         fputs("OpenSSL error while sending HTTPS data\n", stderr);
         ERR_print_errors_fp(stderr);
         goto free_ssl;
      }
      http_bytes_read = https_recv(ssl_result.ssl, _http_msg, HTTP_MSG_CAPACITY);
      if(http_bytes_read <= 0) {
         fputs("Error while reading HTTPS data\n", stderr);
         ERR_print_errors_fp(stderr);
         goto free_ssl;
      }
      if(http_bytes_read > HTTP_MSG_CAPACITY) {
         fprintf(stderr, "Received %d bytes from HTTPS server, max is %d\n", http_bytes_read, HTTP_MSG_CAPACITY);
         goto free_ssl;
      }

      slcsplit(slcnew(_http_msg, (unsigned int)http_bytes_read), "\r\n\r\n", &header, &body);
      if(body.len == 0) {
         fputs("HTTPS server did not include body with response\n", stderr);
         goto free_ssl;
      }
      http_response_body_length = -1;
      in = header;
      do {
         slcsplit(in, "\r\n", &out, &next);
         in = next;

         parsed_response_content_length = _parse_content_length(out);
         if(parsed_response_content_length.ok && parsed_response_content_length.n >= 0) {
            http_response_body_length = parsed_response_content_length.n;
            break;
         }
      } while(next.len > 0);

      if(http_response_body_length <= 0) {
         fputs("HTTPS server did not include body with response\n", stderr);
         goto free_ssl;
      }
      if(http_response_body_length < DNS_HEADER_LEN || DNS_MSG_CAPACITY < http_response_body_length) {
         fputs("HTTPS server contains response that cannot be contained in DNS message\n", stderr);
         goto free_ssl;
      }

      if(udp_sockfd_family == AF_INET)
         dns_bytes_written = sendto(udp_sockfd, body.s, body.len, DNS_FLAGS, (struct sockaddr *)&peer_addr_4, peer_addr_len);
      else
         dns_bytes_written = sendto(udp_sockfd, body.s, body.len, DNS_FLAGS, (struct sockaddr *)&peer_addr_6, peer_addr_len);
      if(dns_bytes_written <= 0)
         perror("Warning: error occurred while sending over DNS");

      free_ssl:
         SSL_shutdown(ssl_result.ssl);
         SSL_free(ssl_result.ssl);
         SSL_CTX_free(ssl_result.ctx);
      done:
         close(tcp_sockfd);
   }
}

