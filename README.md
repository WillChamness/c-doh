# C-DOH
This repo contains the code for a minimal DNS-over-HTTPS server written in C.

# Dependencies
A custom HTTP handler is used for the HTTPS client. As a result, the only external dependency
that this project relies on is `OpenSSL` for encrypting and decrypting data via TLS.

Furthermore, this project relies on POSIX-compliant systems for networking and multithreading.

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


