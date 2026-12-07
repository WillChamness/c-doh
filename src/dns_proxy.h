#ifndef DNS_PROXY_H
#define DNS_PROXY_H

#include <stdbool.h>

void run_dns_proxy(int udp_sockfd, char *https_server, char *https_port, bool use_ipv4, bool use_ipv6, bool trust_ssl_peer);

#endif // !DNS_PROXY_H
