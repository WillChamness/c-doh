#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <limits.h>

#include "stringslice.h"
#include "http.h"

#define UINT_STR_SIZE ((sizeof(unsigned int) * CHAR_BIT) + 1)

int init_http_header(char *buf, size_t buflen, HttpMethod method, const char *path, HttpVersion version, const char *server, uint16_t port) {
   if(path == NULL || server == NULL)
      return 0;

   char method_str[10];
   char version_str[10];
   int bytes_needed;

   switch(method) {
      case HTTP_GET:
         strcpy(method_str, "GET");
         break;
      case HTTP_POST:
         strcpy(method_str, "POST");
         break;
      default:
         return 0;
   }
   switch(version) {
      case HTTP_1_0:
         strcpy(version_str, "HTTP/1.0");
         break;
      case HTTP_1_1:
         strcpy(version_str, "HTTP/1.1");
         break;
      case HTTP_2_0:
         strcpy(version_str, "HTTP/2.0");
         break;
      default:
         return 0;
   }

   bytes_needed = snprintf(buf, buflen, "%s %s %s\r\nHost: %s:%u\r\n\r\n", method_str, path, version_str, server, port);
   buf[buflen - 1] = '\0'; // just in case

   return bytes_needed;
}

int add_http_header(char *header, int current_header_length, size_t header_buflen, const char *header_key, const char *header_value) {
   if(header_key == NULL || header_value == NULL || current_header_length < 0)
      return 0;

   if(header != NULL && (size_t)current_header_length < header_buflen && (size_t)current_header_length >= strlen("\r\n\r\n")) {
      // HeaderKey1: HeaderValue1\r\n
      // HeaderKey2: HeaderValue2\r\n
      // ...
      // HeaderKeyN: HeaderValueN\r\n\r\n
      //                              ^
      //                              delete \r\n. now the header contains 2 less bytes
      current_header_length -= 2;
      int bytes_needed = -2;
      bytes_needed += snprintf(header + current_header_length, header_buflen - current_header_length, "%s: %s\r\n\r\n", header_key, header_value);
      header[header_buflen - 1] = '\0'; // just in case
      return bytes_needed;
   }
   else
      return snprintf(NULL, 0, "%s: %s\r\n\r\n", header_key, header_value);
}

int add_content_length(char *header, int current_header_length, size_t header_buflen, unsigned int content_length) {
   char buf[UINT_STR_SIZE];
   snprintf(buf, UINT_STR_SIZE, "%u", content_length);

   return add_http_header(header, current_header_length, header_buflen, "Content-Length", buf);
}

int http_send(int sockfd, const char *msg, size_t msglen) {
   if(sockfd < 0 || msg == NULL || msglen == 0)
      return 0;

   int bytes_written = 0;
   int total_written = 0;

   // handle partial writes
   while((size_t)total_written < msglen) {
      bytes_written = write(sockfd, msg + total_written, msglen - total_written);
      if(bytes_written <= 0)
         break;
      total_written += bytes_written;
   }

   if(bytes_written == -1)
      return -1;
   else
      return total_written;
}

static ParseIntResult _parse_content_length(StrSlice header_value) {
   StrSlice content_length_header = slcsubstr_ignorecase(header_value, "Content-Length:");
   StrSlice content_length_number = strborrow("");

   if(content_length_header.len > 0) { // Content-Length found
      content_length_number = slcdrop(header_value, content_length_header.len);


      while(content_length_number.len > 0) {
         char c = slchead(content_length_number);
         if(c == ' ' || c == '\r' || c == '\n')
            content_length_number = slctail(content_length_number);
         else
            break;
      }
   }

   return slcparse_int(content_length_number);
}

int add_http_body(char *msg, int msg_len, size_t msg_capacity, const char *body, size_t body_len) {
   if(msg == NULL || msg_len <= 0 || msg_capacity == 0 || body == NULL || body_len == 0)
      return 0;

   int bytes_written = 0;
   for(size_t i = 0; i < body_len; i++) {
      if((size_t)(msg_len + bytes_written) < msg_capacity)
         msg[msg_len + i] = body[i];
      bytes_written++;
   }

   return bytes_written;
}

int http_recv(int sockfd, char *buf, size_t buflen) {
   if(buf == NULL || buflen == 0)
      return 0;

   int bytes_read = 0;
   int total_read = 0;
   int content_length = -1;
   const int bufsv_len = 512;
   char bufsv[512];

   // handle partial reads
   while(content_length < 0) {
      bytes_read = read(sockfd, bufsv, bufsv_len);
         
      if(bytes_read < 0)
         return -1;
      else if(bytes_read == 0)
         return total_read;

      if((size_t)(total_read + bytes_read) < buflen)
         for(int i = 0; i < bytes_read; i++)
            buf[total_read + i] = bufsv[i];

      total_read += bytes_read;
      
      // continue to get total bytes read if this is not true
      if((size_t)total_read < buflen) {
         StrSlice response, header, body;
         response = slcnew(buf, total_read);
         char *delim = "\r\n\r\n";
         slcsplit(response, delim, &header, &body);
         // "\r\n\r\n" was found, get Content-Length if possible
         if(body.len > 0 || header.len == response.len - strlen(delim)) {
            StrSlice current_header, header_value, next_header;
            current_header = header;
            do {
               slcsplit(current_header, "\r\n", &header_value, &next_header);
               current_header = next_header;

               ParseIntResult parsed_content_length = _parse_content_length(header_value);
               if(parsed_content_length.ok && parsed_content_length.n >= 0) {
                  content_length = parsed_content_length.n;
                  content_length -= body.len; // this has already been read
                  break;
               }
            } while(next_header.len > 0);
         }
      }
   }

   while(content_length > 0) {
      bytes_read = read(sockfd, bufsv, bufsv_len);
      if(bytes_read <= 0)
         break;
      if((size_t)(total_read + bytes_read) < buflen)
         for(int i = 0; i < bytes_read; i++)
            buf[total_read + i] = bufsv[i];

      total_read += bytes_read;
      content_length -= bytes_read;
   }

   if(bytes_read == -1)
      return -1;
   else
      return total_read;
}

