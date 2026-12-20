/*
 * mpsslogd — a tiny HTTP server for the HakiOS boot log ring.
 *
 *   GET /mpss  -> /dev/hakios-mpss   (the hakios_mpss_note ring: every tell() line)
 *   GET /klog  -> /dev/klog          (the kernel's own log, if it can be read)
 *   GET /ping  -> "ok"
 *
 * It prints the IPv4 addresses it finds at start (console log), so the Mac can
 * curl http://<that address>:8737/mpss without rebooting to Android.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>

static void
sendall(int fd, const void *data, size_t len)
{
	const char *p = data;

	while (len > 0) {
		ssize_t n = send(fd, p, len, 0);

		if (n <= 0) {
			return;
		}
		p += n;
		len -= (size_t)n;
	}
}

static ssize_t
readfile(const char *path, char *buf, size_t cap)
{
	int fd = open(path, O_RDONLY);
	ssize_t total = 0;

	if (fd < 0) {
		return -1;
	}
	while ((size_t)total < cap) {
		ssize_t n = read(fd, buf + total, cap - (size_t)total);

		if (n <= 0) {
			break;
		}
		total += n;
	}
	close(fd);
	return total;
}

static void
print_addresses(void)
{
	struct ifaddrs *ifa, *p;

	if (getifaddrs(&ifa) != 0) {
		printf("mpsslogd: getifaddrs: %s\n", strerror(errno));
		return;
	}
	for (p = ifa; p != NULL; p = p->ifa_next) {
		char host[64];
		struct sockaddr_in *sin;

		if (p->ifa_addr == NULL || p->ifa_addr->sa_family != AF_INET) {
			continue;
		}
		sin = (struct sockaddr_in *)p->ifa_addr;
		if (inet_ntop(AF_INET, &sin->sin_addr, host, sizeof(host)) == NULL) {
			continue;
		}
		printf("mpsslogd: %s %s\n", p->ifa_name, host);
	}
	freeifaddrs(ifa);
}

int
main(int argc, char **argv)
{
	int port = 8737;
	int s, one = 1;
	struct sockaddr_in a;

	if (argc > 1) {
		port = atoi(argv[1]);
	}

	print_addresses();
	s = socket(AF_INET, SOCK_STREAM, 0);
	if (s < 0) {
		printf("mpsslogd: socket: %s\n", strerror(errno));
		return 1;
	}
	setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
	memset(&a, 0, sizeof(a));
	a.sin_family = AF_INET;
	a.sin_port = htons((uint16_t)port);
	a.sin_addr.s_addr = htonl(INADDR_ANY);
	if (bind(s, (struct sockaddr *)&a, sizeof(a)) != 0 || listen(s, 8) != 0) {
		printf("mpsslogd: bind/listen %d: %s\n", port, strerror(errno));
		return 1;
	}
	printf("mpsslogd: listening on port %d\n", port);

	for (;;) {
		int c = accept(s, NULL, NULL);
		char req[512];
		ssize_t n;
		const char *path;
		char *buf;

		if (c < 0) {
			continue;
		}
		n = recv(c, req, sizeof(req) - 1, 0);
		if (n <= 0) {
			close(c);
			continue;
		}
		req[n] = 0;

		if (strstr(req, "GET /ping") != NULL) {
			sendall(c, "HTTP/1.0 200 OK\r\nContent-Length: 2\r\n\r\nok", 36);
			close(c);
			continue;
		}

		path = "/dev/hakios-mpss";
		if (strstr(req, "GET /klog") != NULL) {
			path = "/dev/klog";
		}
		buf = malloc(4 * 1024 * 1024);
		if (buf == NULL) {
			close(c);
			continue;
		}
		n = readfile(path, buf, 4 * 1024 * 1024);
		if (n < 0) {
			char msg[256];
			int ml = snprintf(msg, sizeof(msg), "cannot read %s: %s\n", path, strerror(errno));

			sendall(c, msg, (size_t)ml);
		} else {
			char hdr[256];
			int hl = snprintf(hdr, sizeof(hdr),
			    "HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\nContent-Length: %ld\r\n\r\n", (long)n);

			sendall(c, hdr, (size_t)hl);
			sendall(c, buf, (size_t)n);
		}
		free(buf);
		close(c);
	}
}
