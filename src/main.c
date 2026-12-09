#include <arpa/inet.h>
#include <assert.h>
#include <netdb.h>
#include <openssl/tls1.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <openssl/ssl.h>

#include "cli.h"
#include "dns_proxy.h"

#define HTTP_BUFLEN 16 * 1024

int init_dns_sockfd() {
   int sockfd, bind_err, gai_errno;
   struct addrinfo hints;
   struct addrinfo *result, *rp;

   assert(!(CLI_ARGS.use_ipv4 && CLI_ARGS.use_ipv6));

   memset(&hints, 0, sizeof(struct addrinfo));
   if(!CLI_ARGS.use_ipv4 && !CLI_ARGS.use_ipv6)
      hints.ai_family = AF_UNSPEC; // IPv4 or IPv6
   else if(CLI_ARGS.use_ipv4)
      hints.ai_family = AF_INET; //IPv4 only
   else
      hints.ai_family = AF_INET6; // IPv6 only
   hints.ai_socktype = SOCK_DGRAM; // UDP
   hints.ai_flags = 0;
   hints.ai_protocol = IPPROTO_UDP;

   gai_errno = getaddrinfo(CLI_ARGS.bind_addr, CLI_ARGS.bind_port, &hints, &result);
   if(gai_errno != 0) {
      fprintf(stderr, "Unable to get IP info: %s (Errno: %d)\n", gai_strerror(gai_errno), gai_errno);
      return -1;
   }

   for(rp = result; rp != NULL; rp = rp->ai_next) {
      sockfd = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
      if(sockfd != -1) {
         bind_err = bind(sockfd, rp->ai_addr, rp->ai_addrlen);
         if(bind_err == -1)
            close(sockfd);
         else
            break; // successfully bound
      }
   }

   freeaddrinfo(result);

   if(rp == NULL) {
      fprintf(stderr, "Unable to bind to '%s:%s'\n", CLI_ARGS.bind_addr, CLI_ARGS.bind_port);
      return -1;
   }

   return sockfd;
}

int main(int argc, char **argv) {
   int udp_sockfd;

   parse_args(argc, argv);
   udp_sockfd = init_dns_sockfd();

   if(udp_sockfd != -1) {
      printf("Listening for DNS requests on %s:%s\n", CLI_ARGS.bind_addr, CLI_ARGS.bind_port);
      run_dns_proxy(udp_sockfd);
      close(udp_sockfd);
   }

   return EXIT_FAILURE;
}

