/* SPDX-License-Identifier: BSD-2-Clause
 * Copyright (c) 2026 The Blueberry Pie OS Authors
 */

#ifndef SEATD_PIE_H
#define SEATD_PIE_H

#include <sys/types.h>

struct sockaddr_un;

int pie_socket(const char *path, struct sockaddr_un *addr);
const char *pie_enter_socket_dir(const char *path);
int pie_get_peer(int fd, pid_t *pid, uid_t *uid, gid_t *gid);
int pie_open_evdev(const char *path);

#endif
