/* SPDX-License-Identifier: BSD-2-Clause
 * Copyright (c) 2026 The Blueberry Pie OS Authors
 */

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "pie.h"

int pie_socket(const char *path, struct sockaddr_un *addr) {
	size_t len = strlen(path);
	if (len == 0 || len >= sizeof addr->sun_path) {
		errno = len == 0 ? EINVAL : ENAMETOOLONG;
		return -1;
	}

	addr->sun_family = AF_UNIX;
	memcpy(addr->sun_path, path, len + 1);
#ifdef __MACH__
	addr->sun_len = SUN_LEN(addr);
#endif

	int fd = socket(AF_UNIX, SOCK_STREAM, 0);
	if (fd == -1) {
		return -1;
	}

	int flags = fcntl(fd, F_GETFL);
	if (flags == -1 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1 ||
	    fcntl(fd, F_SETFD, FD_CLOEXEC) == -1) {
		int error = errno;
		close(fd);
		errno = error;
		return -1;
	}
	return fd;
}
