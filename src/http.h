#ifndef HTTP_LIB_H
#define HTTP_LIB_H

typedef enum {
   HTTP_GET,
   HTTP_POST,
} HttpMethod;

typedef enum {
   HTTP_1_0,
   HTTP_1_1,
   HTTP_2_0
} HttpVersion;

/*
 * Initializes the buffer so that it contains a valid HTTP header.
 * Returns the total number of bytes needed to write to the buffer,
 * not including the null character. If the output is greater than
 * or equal to the buflen, then the HTTP header was truncated and
 * is not valid.
 *
 * @param buf The buffer to write to
 * @param buflen The total number of bytes that can be written to the buffer
 * @param method An HTTP Method
 * @param path The path in the URI, which may also contain a query string
 * @param version The HTTP version
 * @param server An IP address or hostname
 * @param port The TCP port the server is listening on
 * @return The number of bytes needed to create a valid HTTP header, not including the null character
 */
int init_http_header(char *buf, size_t buflen, HttpMethod method, const char *path, HttpVersion version, const char *server, uint16_t port);

/*
 * Adds a header key and value to a valid HTTP header. Returns the
 * total number of bytes needed to write to the header, not including
 * the null character. If the output + current_header_length >= header_buflen,
 * then the HTTP header was truncated and is no longer valid.
 * 
 * @param header The HTTP header
 * @param current_header_length The length of the header
 * @param header_buflen The max number of characters that the header can contain
 * @param header_key The key of the new header
 * @param header_value The value of the new header
 * @return The number of bytes needed to add to the HTTP header, not including the null character
 */
int add_http_header(char *header, int current_header_length, size_t header_buflen, const char *header_key, const char *header_value);

/*
 * Adds a Content-Length value to the header.
 * This is the same as calling add_http_header(header, len, buflen, "Content-Length", content_length)
 *
 * @param header the HTTP header
 * @param current_header_leangth The length of the header
 * @param header_buflen The max number of characters that the header can contain
 * @param content_length The number of bytes in the body
 * @return The number of bytes needed to add to the HTTP header, not including the null character
 */
int add_content_length(char *header, int current_header_length, size_t header_buflen, unsigned int content_length);

/*
 * Copies the bytes to the body of the HTTP message. This function should be called
 * after the header has been completed.
 *
 * @param msg The HTTP message so far
 * @param msg_len The length of the HTTP message so far
 * @param msg_capacity The maximum length of the HTTP message
 * @param bytes The source to copy from
 * @return The number of bytes copied, not including the null character
 */
int add_http_body(char *msg, int msg_len, size_t msg_capacity, const char *body, size_t body_len);

/*
 * Sends an HTTP message via the socket.
 *
 * @param sockfd The socket used to communicate with the server
 * @param msg The HTTP message
 * @param msglen The number of bytes to send to the server
 * @return -1 if something went wrong; otherwise, the number of bytes sent
 */
int http_send(int sockfd, const char *msg, size_t msglen);

/*
 * Listens for an HTTP message via the socket. Does not write
 * a null character to the buffer. If the buflen does not contain
 * enough characters, this function will continue to receive from
 * the server but will stop copying the data.
 *
 * @param sockfd The socket used to communicate with the server
 * @param buf The buffer to copy the server's message to
 * @param buflen The maximum number of bytes to write
 * @param -1 if something went wrong; otherwise, the number of bytes needed to write to the buffer
 */
int http_recv(int sockfd, char *buf, size_t buflen);

#endif // HTTP_LIB_H
