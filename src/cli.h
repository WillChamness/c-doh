#ifndef CLI_PARSE_H
#define CLI_PARSE_H

#include <stdbool.h>

#define CLI_STR_CAPACITY 512

typedef struct {
   char https_server[CLI_STR_CAPACITY];
   char https_port[CLI_STR_CAPACITY];
   char bind_addr[CLI_STR_CAPACITY];
   char bind_port[CLI_STR_CAPACITY];
   bool use_ipv4;
   bool use_ipv6;
   bool trust_ssl_peer;
} CliArgs;

extern CliArgs CLI_ARGS;

void parse_args(int argc, char **argv);

#endif // !CLI_PARSE_H
