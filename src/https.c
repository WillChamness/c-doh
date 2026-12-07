#include <arpa/inet.h>
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <string.h>
#include <netdb.h>
#include <unistd.h>
#include <openssl/ssl.h>
#include <openssl/err.h>

#include "stringslice.h"

#include "https.h"

#define BUFSV_SIZE 512

static ParseIntResult _parse_content_length(StrSlice candidate);

SSL_Init_Result init_ssl_conn(int tcp_sockfd, char *ssl_peer_addr, bool trust_ssl_peer) {
   SSL_Init_Result result;
   struct in_addr ipv4;
   struct in6_addr ipv6;
   int ssl_retval;

   result.ctx = NULL;
   result.ssl = NULL;

   result.ctx = SSL_CTX_new(TLS_client_method());
   if(result.ctx == NULL) {
      fputs("Cannot initialize SSL context\n", stderr);
      goto done;
   }
   if(!trust_ssl_peer) {
      SSL_CTX_set_default_verify_paths(result.ctx);
      SSL_CTX_set_verify(result.ctx, SSL_VERIFY_PEER, NULL);
   }
   result.ssl = SSL_new(result.ctx);
   if(result.ssl == NULL) {
      fputs("Cannot initialize SSL\n", stderr);
      goto release_ssl_ctx;
   }
   if(SSL_set_fd(result.ssl, tcp_sockfd) != 1) {
      fputs("Unable to associate socket with SSL\n", stderr);
      goto release_ssl_conn;
   }
   if(inet_pton(AF_INET, ssl_peer_addr, &ipv4) > 0 || inet_pton(AF_INET6, ssl_peer_addr, &ipv6) > 0)
      SSL_set1_ipaddr(result.ssl, ssl_peer_addr);
   else {
      SSL_set1_dnsname(result.ssl, ssl_peer_addr);
      if(SSL_set_tlsext_host_name(result.ssl, ssl_peer_addr) != 1) {
         fputs("Unable to set SSL hostname\n", stderr);
         goto release_ssl_conn;
      }
   }

   ssl_retval = SSL_connect(result.ssl);
   if(ssl_retval != 1) {
      int ssl_errno = SSL_get_error(result.ssl, ssl_retval);
      fprintf(stderr, "Unable to complete TLS handshake. OpenSSL errno: %d\n", ssl_errno);
      ERR_print_errors_fp(stderr);
      goto release_ssl_conn;
   }

   ssl_retval = SSL_connect(result.ssl);
   if(ssl_retval != 1) {
      int ssl_errno = SSL_get_error(result.ssl, ssl_retval);
      fprintf(stderr, "Unable to complete TLS handshake (OpenSSL errno: %d):\n", ssl_errno);
      ERR_print_errors_fp(stderr);
      goto release_ssl_conn;
   }

   goto done;

   release_ssl_conn:
      SSL_shutdown(result.ssl);
      SSL_free(result.ssl);
      result.ssl = NULL;
   release_ssl_ctx:
      SSL_CTX_free(result.ctx);
      result.ctx = NULL;
   done:
      return result;
}

int https_send(SSL *ssl_conn, char *msg, size_t msglen) {
   if(ssl_conn == NULL || msg == NULL || msglen == 0)
      return 0;

   int bytes_written = 0;
   int total_written = 0;

   // handle partial writes
   while((size_t)total_written < msglen) {
      bytes_written = SSL_write(ssl_conn, msg + total_written, msglen - total_written);
      if(bytes_written <= 0)
         break;
      total_written += bytes_written;
   }

   if(bytes_written < 0)
      return bytes_written;
   else
      return total_written;
}

int https_recv(SSL *ssl_conn, char *buf, size_t buflen) {
   const int BYTES_TO_READ = 20;
   int read_retval, total_read, content_length;
   StrSlice slice, candidate, header, body, in, out, next;

   if(ssl_conn == NULL || buf == NULL || buflen == 0)
      return 0;

   read_retval = 0;
   total_read = 0;
   content_length = -1;

   // read bytes from server and parse buffer for Content-Length
   while(content_length < 0) {
      if((size_t)(total_read + BYTES_TO_READ) <= buflen)
         read_retval = SSL_read(ssl_conn, buf + total_read, BYTES_TO_READ);
      else if(buflen > (size_t)total_read) // buf can still contain characters
         read_retval = SSL_read(ssl_conn, buf + total_read, buflen - (size_t)total_read);
      else {
         puts("Warning: potentially read too many bytes from HTTPS server\n");
         return total_read;
      }

      int bytes_read = read_retval;
      total_read += bytes_read;

      if(total_read < 0) {
         fputs("Unrecoverable error: integer overflow occured: read too many bytes from HTTPS server\n", stderr);
         exit(1);
      }
      if(read_retval < 0)
         return read_retval;
      if(bytes_read == 0)
         return total_read;
      if((size_t)total_read <= strlen("\r\n\r\n"))
         continue;

      /*
       * goal: find \r\n\r\n from buffer
       *
       * after packet 1:
       *    Key1: Value1\r\n
       *    Key2: Value2\r\n\r
       *                       ^ 
       *                       total_read
       * after packet 2:
       *    Key1: Value1\r\n
       *    Key2: Value2\r\n\r\nHello world!
       *                                     ^ 
       *                                     total_read
       *
       * need to go back bytes_read bytes to check for \r\n\r\n. if this was split across
       * two packets, then need to go back another strlen("\r\n\r\n") bytes
       */
      slice = slcnew(buf, total_read);
      if(total_read == bytes_read) // need to check if this is the first packet
         candidate = slice;
      else
         candidate = slcslice(slice, total_read - bytes_read - strlen("\r\n\r\n"), slice.len);
      if(!slccontains(candidate, "\r\n\r\n"))
         continue;

      slcsplit(slice, "\r\n\r\n", &header, &body);
      if(body.len > 0 || slccmpstr(slcdrop(header, header.len - strlen("\r\n\r\n")), "\r\n\r\n") == 0) { // \r\n\r\n could be at the very end of the slice
         // \r\n\r\n found, get Content-Length if possible
         in = header;
         do {
            slcsplit(in, "\r\n", &out, &next);
            in = next;

            ParseIntResult possible_content_length = _parse_content_length(out);
            if(possible_content_length.ok && possible_content_length.n > 0) {
               content_length = possible_content_length.n;
               content_length -= body.len; // this has already been read
               break;
            }
         } while(next.len > 0);
      }
   }

   while(content_length > 0) {
      if((size_t)(total_read + BYTES_TO_READ) <= buflen)
         read_retval = SSL_read(ssl_conn, buf + total_read, BYTES_TO_READ);
      else if(buflen > (size_t)total_read) // buf can still contain characters
         read_retval = SSL_read(ssl_conn, buf + total_read, buflen - (size_t)total_read);
      else {
         puts("Warning: potentially read too many bytes from HTTPS server\n");
         return total_read;
      }

      int bytes_read = read_retval;
      total_read += bytes_read;
      content_length -= bytes_read;

      if(total_read < 0) {
         fputs("Unrecoverable error: integer overflow occured: read too many bytes from HTTPS server\n", stderr);
         exit(1);
      }
      if(read_retval < 0)
         return read_retval;
      if(bytes_read == 0)
         return total_read;
   }

   return total_read;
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
