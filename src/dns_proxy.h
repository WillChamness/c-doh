#ifndef DNS_PROXY_H
#define DNS_PROXY_H

#include <stdbool.h>

/*
 * Handles all DNS requests over UDP forever or until
 * there is an unrecoverable error
 *
 * @param udp_sockfd The UDP socket, which should be bound
 */
void run_dns_proxy(int udp_sockfd);

#endif // !DNS_PROXY_H
