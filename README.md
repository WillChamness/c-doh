# C-DOH

This repo contains the code for a DNS-over-HTTPS server written in C.

# Dependencies

- [glibc](https://www.gnu.org/software/libc/) which is standard in many Linux distributions
- [OpenSSL](https://openssl-library.org/) version 4 for encrypting and decrypting data
- POSIX-compliant systems for networking and multithreading

# Features

This implementation of DNS and HTTPS is lightweight with minimal dependencies. Instead of using 
a third-party HTTPS library, this project uses a custom HTTP handler along with a rock-stable
library for TLS to provide secure, private responses to local DNS queries. `C-DOH` is ideal for
handling upstream requests from servers that cache responses, such as [dnsmasq](https://dnsmasq.org/doc.html).

# Usage

```
Usage: cdoh [https_server] [https_port] [OPTIONS]

Options:
-b, --bind-address            IP address to listen for DNS requests (default: '127.0.0.1' or '::1')
-h, --help                    Print this message and exit
-p, --port                    Port to listen for DNS requests (default: '5053')
-4                            Force the use of IPv4 (conflicts with '-6')
-6                            Force the use of IPv6 (conflicts with '-4')
--trust-ssl-peer              Do not verify SSL connection (generally not recommended)
```


