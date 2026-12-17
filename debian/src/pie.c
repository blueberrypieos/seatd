/* SPDX-License-Identifier: BSD-2-Clause
 * Copyright (c) 2026 The Blueberry Pie OS Authors
 */

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/ucred.h>
#include <sys/un.h>
#include <unistd.h>
#include <dev/evdev/input.h>

#include "evdev.h"
#include "pie.h"

static int open_socket_dir(int parent, const char *name) {
	int fd = openat(parent, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
	if (fd == -1) {
		return -1;
	}
	struct stat st;
	int error;
	if (fstat(fd, &st) == -1) {
		error = errno;
	} else if (st.st_uid != 0 || (st.st_mode & (S_IWGRP | S_IWOTH))) {
		error = EACCES;
	} else {
		return fd;
	}
	close(fd);
	errno = error;
	return -1;
}

const char *pie_enter_socket_dir(const char *path) {
	char component[sizeof(((struct sockaddr_un *)0)->sun_path)];
	size_t len = strlen(path);
	if (len == 0 || path[len - 1] == '/' || len >= sizeof component) {
		errno = len >= sizeof component ? ENAMETOOLONG : EINVAL;
		return NULL;
	}

	int dir = open_socket_dir(AT_FDCWD, *path == '/' ? "/" : ".");
	if (dir == -1) {
		return NULL;
	}
	const char *slash;
	while ((slash = strchr(path, '/')) != NULL) {
		if (slash != path) {
			size_t n = slash - path;
			memcpy(component, path, n);
			component[n] = '\0';
			int next = open_socket_dir(dir, component);
			int error = errno;
			close(dir);
			if (next == -1) {
				errno = error;
				return NULL;
			}
			dir = next;
		}
		path = slash + 1;
	}
	int ret = fchdir(dir);
	int error = errno;
	close(dir);
	if (ret == -1) {
		errno = error;
		return NULL;
	}
	return path;
}

int pie_get_peer(int fd, pid_t *pid, uid_t *uid, gid_t *gid) {
	struct xucred cred;
	socklen_t len = sizeof cred;
	if (getsockopt(fd, SOL_LOCAL, LOCAL_PEERCRED, &cred, &len) == -1) {
		return -1;
	}
	if (len != sizeof cred || cred.cr_version != XUCRED_VERSION || cred.cr_ngroups < 1 ||
	    (size_t)cred.cr_ngroups > sizeof cred.cr_groups / sizeof cred.cr_groups[0]) {
		errno = EINVAL;
		return -1;
	}

	len = sizeof *pid;
	if (getsockopt(fd, SOL_LOCAL, LOCAL_PEERPID, pid, &len) == -1) {
		return -1;
	}
	if (len != sizeof *pid || *pid <= 0) {
		errno = EINVAL;
		return -1;
	}
	*uid = cred.cr_uid;
	*gid = cred.cr_groups[0];
	return 0;
}

int pie_open_evdev(const char *path) {
	static const char prefix[] = "/dev/input/event";
	if (strncmp(path, prefix, sizeof prefix - 1) != 0) {
		errno = EACCES;
		return -1;
	}
	const char *number = path + sizeof prefix - 1;
	if (*number == '\0' || number[strspn(number, "0123456789")] != '\0') {
		errno = EACCES;
		return -1;
	}

	int dir = open("/dev/input", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
	if (dir == -1) {
		return -1;
	}
	int fd = openat(dir, path + sizeof "/dev/input/" - 1,
			O_RDWR | O_NOCTTY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
	int error = errno;
	close(dir);
	if (fd == -1) {
		errno = error;
		return -1;
	}

	struct stat st;
	int version;
	if (fstat(fd, &st) == -1) {
		error = errno;
	} else if (!S_ISCHR(st.st_mode)) {
		error = ENODEV;
	} else if (ioctl(fd, EVIOCGVERSION, &version) == -1) {
		error = errno;
	} else {
		return fd;
	}
	close(fd);
	errno = error;
	return -1;
}

int evdev_revoke(int fd) {
	int ret;
	do {
		ret = ioctl(fd, EVIOCREVOKE, NULL);
	} while (ret == -1 && errno == EINTR);
	return ret;
}
