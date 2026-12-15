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

# Installation

## Linux

Download, extract, and run. Make sure you have `libcrypto.so.4` and `libssl.so.4` installed on your system.

If you want to run the app as a system service with `systemd`, create `/etc/systemd/system/c-doh.service` and
add the following:

```
[Unit]
Description=DNS over HTTPS proxy
After=network.target

[Service]
Type=simple
ExecStart=/path/to/executable/cdoh

[Install]
WantedBy=multi-user.target
```

When completed, run `systemctl enable c-doh` to run automatically after boot and `systemctl start c-doh` to run now.

## Windows

Since Windows is not POSIX-compliant, an additional dependency is required. Download [Cygwin](https://cygwin.com/)
and confirm the following are installed:

- `openssl` 4.0.0.0 or higher
- `ca-certificates`

Cygwin may have the SSL certificates in the `/etc/pki/tls/cert.pem` file. However, OpenSSL 4 looks in `/usr/local/ssl` for this
file instead. *If neccessary*, create a symlink to `cert.pem` with the following command in the `Cygwin` terminal:

```
ln -s /etc/pki/tls/cert.pem /usr/local/ssl/cert.pem
```

Download the archive containing the executable built for `Cygwin`, exctract, and run in the `Cygwin` terminal. Make sure you have 
`cygcrypto-4.dll` and `cygssl-4.dll`installed on the system.

If you want to run the app as a system service that runs automatically at boot and can be interacted with `sc.exe`, run the 
following command in the `Cygwin` terminal:

```
cygrunsrv --install C-DOH \
   --path /path/to/executable/cdoh \
   --args "-b 127.0.0.1 8.8.8.8 443" \
   --type auto \
   --stdout /var/log/cdoh.log \
   --stderr /var/log/cdoh_err.log \
   --env "PATH=/usr/local/bin:/usr/bin"
```

Start the service now by running the following: `cygrunsrv --start C-DOH`

Check the status of the service in `Command Prompt` with this command:

```
sc.exe query C-DOH
```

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


