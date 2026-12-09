#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#include "cli.h"
#include "stringslice.h"

CliArgs CLI_ARGS;

static void _print_help(char **argv) {
   printf("Usage: %s [https_server] [https_port] [OPTIONS]\n", argv[0]);
   printf("\n");
   printf("Options:\n");
   printf("-b, --bind-address            IP address to listen for DNS requests (default: '127.0.0.1' or '::1')\n");
   printf("-h, --help                    Print this message and exit\n");
   printf("-p, --port                    Port to listen for DNS requests (default: '5053')\n");
   printf("-4                            Force the use of IPv4 (conflicts with '-6')\n");
   printf("-6                            Force the use of IPv6 (conflicts with '-4')\n");
   printf("--trust-ssl-peer              Do not verify SSL connection (generally not recommended)\n");
   printf("\n");
}

static void _print_help_and_exit(char **argv, int retval) {
   _print_help(argv);
   exit(retval);
}

static void _read_arg_and_copy(int argc, char **argv, int i, char *arg_str) {
   if(i >= argc || arg_str == NULL)
      return;

   char *arg = argv[i];
   strncpy(arg_str, arg, CLI_STR_CAPACITY - 1);
   arg_str[CLI_STR_CAPACITY - 1] = '\0'; // just in case
}

void parse_args(int argc, char **argv) {
   const unsigned int MAX_PORT_VALUE = 65535;
   const char *DEFAULT_BIND_ADDRESS_V4 = "127.0.0.1";
   const char *DEFAULT_BIND_ADDRESS_V6 = "::1";
   const char *DEFAULT_BIND_PORT = "5053";
   int i;
   ParseUIntResult parsed_port;

   CLI_ARGS.https_port[0] = '\0';
   CLI_ARGS.https_port[0] = '\0';
   CLI_ARGS.bind_addr[0] = '\0';
   CLI_ARGS.bind_port[0] = '\0';
   CLI_ARGS.use_ipv4 = false;
   CLI_ARGS.use_ipv6 = false;
   CLI_ARGS.trust_ssl_peer = false;

   if(argc < 3)
      _print_help_and_exit(argv, EXIT_FAILURE);

   i = 1;
   while(i < argc) {
      char *curr = argv[i];
      if(strcmp(curr, "-b") == 0 || strcmp(curr, "--bind-address") == 0) {
         i++;
         _read_arg_and_copy(argc, argv, i, CLI_ARGS.bind_addr);
      }
      else if(strcmp(curr, "-h") == 0 || strcmp(curr, "--help") == 0)
         _print_help_and_exit(argv, EXIT_SUCCESS);
      else if(strcmp(curr, "-p") == 0 || strcmp(curr, "--port") == 0) {
         i++;
         _read_arg_and_copy(argc, argv, i, CLI_ARGS.bind_port);
      }
      else if(strcmp(curr, "-4") == 0)
         CLI_ARGS.use_ipv4 = true;
      else if(strcmp(curr, "-6") == 0)
         CLI_ARGS.use_ipv6 = true;
      else if(strcmp(curr, "--trust-ssl-peer") == 0)
         CLI_ARGS.trust_ssl_peer = true;
      else {
         if(strlen(CLI_ARGS.https_server) == 0)
            _read_arg_and_copy(argc, argv, i, CLI_ARGS.https_server);
         else if(strlen(CLI_ARGS.https_port) == 0)
            _read_arg_and_copy(argc, argv, i, CLI_ARGS.https_port);
         else
            _print_help_and_exit(argv, EXIT_FAILURE);
      }
      i++;
   }

   if(CLI_ARGS.use_ipv4 && CLI_ARGS.use_ipv6)
      _print_help_and_exit(argv, EXIT_FAILURE);

   if(strlen(CLI_ARGS.bind_addr) == 0) {
      const char *bind_address = CLI_ARGS.use_ipv6 ? DEFAULT_BIND_ADDRESS_V6 : DEFAULT_BIND_ADDRESS_V4;
      strncpy(CLI_ARGS.bind_addr, bind_address, CLI_STR_CAPACITY);
      CLI_ARGS.bind_addr[CLI_STR_CAPACITY - 1] = '\0'; // just in case
   }
   if(strlen(CLI_ARGS.bind_port) == 0) {
      strncpy(CLI_ARGS.bind_port, DEFAULT_BIND_PORT, CLI_STR_CAPACITY);
      CLI_ARGS.bind_port[CLI_STR_CAPACITY - 1] = '\0'; // just in case
   }

   parsed_port = slcparse_uint(strborrow(CLI_ARGS.https_port));
   if(!parsed_port.ok || parsed_port.n > MAX_PORT_VALUE)
      _print_help_and_exit(argv, EXIT_FAILURE);
   parsed_port = slcparse_uint(strborrow(CLI_ARGS.bind_port));
   if(!parsed_port.ok || parsed_port.n > MAX_PORT_VALUE)
      _print_help_and_exit(argv, EXIT_FAILURE);
}
