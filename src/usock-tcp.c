/*
 * MIT License
 *
 * Copyright (c) 2023-2026 Underview
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

#include <sys/socket.h>
#include <sys/un.h>

#include "log.h"
#include "macros.h"

#include "usock-tcp.h"

/*
 * Unix domain socket path length size defined in <sys/un.h>.
 */
#define UNIX_PATH_SIZE 108

/*
 * @brief Structure defining UDO Unix Socket TCP context.
 *
 * @member err    - Stores information about the error that occured
 *                  for the given context and may later be retrieved
 *                  by caller.
 * @member free   - If structure allocated with calloc(3) member will be
 *                  set to true. So that the api knows to call free(3) when
 *                  destroying the context.
 * @member server - Boolean used during destruction of unix domain socket.
 *                  That only lets the unix domain socket server delete the
 *                  unix domain socket file. This ensures if a client disconnects
 *                  the unix file doesn't get removed. Preventing future clients
 *                  from connecting or reconnecting.
 * @member fd     - File descriptor to the open TCP unix domain socket.
 * @member addr   - Stores byte information about the TCP unix domain socket
 *                  context. Is used for client connect(2) and server accept(2).
 */
struct udo_usock_tcp
{
	struct udo_log_error_struct err;
	uint8_t                     free;
	uint8_t                     server;
	int                         fd;
	struct sockaddr_un          addr;
};


/*****************************************
 * Start of global to C source functions *
 *****************************************/

static int
p_set_sock_opts (struct udo_usock_tcp *usock,
                 const int sock_fd)
{
	int err = -1;

	const int enable = 1;

	err = setsockopt(sock_fd, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(int));
	if (err == -1) {
		udo_log_set_error(usock, errno, "setsockopt: %s", strerror(errno));
		close(sock_fd);
		return -1;
	}

	return 0;
}


static struct udo_usock_tcp *
p_create_sock (struct udo_usock_tcp *p_sock,
               const void *p_usock_info)
{
	int err = -1;

	struct udo_usock_tcp *usock = p_sock;

	const struct udo_usock_tcp_create_info
	{
		const char *unix_path;
	} *usock_info = p_usock_info;

	if (!usock_info || \
	    !(usock_info->unix_path))
	{
		udo_log_error("Incorrect data passed\n");
		return NULL;
	}

	if (!usock) {
		usock = calloc(1, sizeof(struct udo_usock_tcp));
		if (!usock) {
			udo_log_error("calloc: %s\n", strerror(errno));
			return NULL;
		}

		usock->free = true;
	}

	usock->fd = socket(AF_UNIX, SOCK_STREAM, 0);
	if (usock->fd == -1) {
		udo_log_error("socket: %s\n", strerror(errno));
		udo_usock_tcp_destroy(usock);
		return NULL;
	}

	err = p_set_sock_opts(usock, usock->fd);
	if (err == -1) {
		udo_log_error("%s\n", udo_log_get_error(usock));
		udo_usock_tcp_destroy(usock);
		return NULL;
	}

	usock->addr.sun_family = AF_UNIX;
	snprintf(usock->addr.sun_path, UNIX_PATH_SIZE, "%s", usock_info->unix_path);

	return usock;
}

/***************************************
 * End of global to C source functions *
 ***************************************/


/*******************************************
 * Start of udo_usock_tcp_server functions *
 *******************************************/

struct udo_usock_tcp *
udo_usock_tcp_server_create (struct udo_usock_tcp *p_sock,
                             const void *p_usock_info)
{
	int err = -1;

	struct udo_usock_tcp *usock = NULL;

	const struct udo_usock_tcp_server_create_info *usock_info = p_usock_info;

	usock = p_create_sock(p_sock, p_usock_info);
	if (!usock)
		return NULL;

	err = bind(usock->fd, (struct sockaddr*) &(usock->addr),
			sizeof(struct sockaddr_un));
	if (err == -1) {
		udo_usock_tcp_destroy(usock);
		udo_log_error("bind: %s\n", strerror(errno));
		return NULL;
	}

	usock->server = 1;

	err = listen(usock->fd, usock_info->connections);
	if (err == -1) {
		udo_usock_tcp_destroy(usock);
		udo_log_error("listen: %s\n", strerror(errno));
		return NULL;
	}

	return usock;
}


int
udo_usock_tcp_server_accept (struct udo_usock_tcp *usock,
                             struct sockaddr_un *p_addr)
{
	struct sockaddr_un inaddr;
	struct sockaddr_un *addr = NULL;

	int client_sock = -1, err = -1, enabled = 1;

	socklen_t len = sizeof(struct sockaddr_un);

	if (!usock)
		return -1;

	addr = (p_addr) ? p_addr : &inaddr;
	client_sock = accept(usock->fd, (struct sockaddr*)addr, &len);
	if (client_sock == -1) {
		udo_log_set_error(usock, errno, "accept: %s", strerror(errno));
		return -1;
	}

	err = setsockopt(client_sock, SOL_SOCKET, SO_KEEPALIVE, &enabled, sizeof(int));
	if (err == -1) {
		udo_log_set_error(usock, errno, "accept: %s", strerror(errno));
		close(client_sock);
		return -1;
	}

	udo_log_info("[+] Connected client fd '%d' at '%s'\n",
	             client_sock, usock->addr.sun_path);

	return client_sock;
}

/*****************************************
 * End of udo_usock_tcp_server functions *
 *****************************************/


/*******************************************
 * Start of udo_usock_tcp_client functions *
 *******************************************/

struct udo_usock_tcp *
udo_usock_tcp_client_create (struct udo_usock_tcp *p_sock,
                             const void *usock_info)
{
	struct udo_usock_tcp *usock = NULL;

	usock = p_create_sock(p_sock, usock_info);
	if (!usock)
		return NULL;

	return usock;
}


int
udo_usock_tcp_client_connect (struct udo_usock_tcp *usock)
{
	int err = -1;

	if (!usock)
		return -1;

	if (usock->fd <= 0) {
		udo_log_set_error(usock, UDO_LOG_ERR_INCORRECT_DATA, "");
		return -1;
	}

	err = connect(usock->fd, (struct sockaddr*)&(usock->addr),
			sizeof(struct sockaddr_un));
	if (err == -1) {
		udo_log_set_error(usock, errno, "connect: %s", strerror(errno));
		return -1;
	}

	udo_log_success("[+] Connected to <unix_path> '%s'\n", usock->addr.sun_path);

	return 0;
}


ssize_t
udo_usock_tcp_client_send_data (struct udo_usock_tcp *usock,
                                const void *data,
                                const size_t size,
                                const void *usock_info)
{
	if (!usock)
		return -1;

	return udo_usock_tcp_send_data(usock->fd, data, size, usock_info);
}

/*****************************************
 * End of udo_usock_tcp_client functions *
 *****************************************/


/****************************************
 * Start of udo_usock_tcp_get functions *
 ****************************************/

int
udo_usock_tcp_get_fd (struct udo_usock_tcp *usock)
{
	if (!usock)
		return -1;

	return usock->fd;
}


const char *
udo_usock_tcp_get_unix_path (struct udo_usock_tcp *usock)
{
	if (!usock || \
	    !(*usock->addr.sun_path))
	{
		return NULL;
	}

	return usock->addr.sun_path;
}

/**************************************
 * End of udo_usock_tcp_get functions *
 **************************************/


/********************************************
 * Start of udo_usock_tcp_destroy functions *
 ********************************************/

void
udo_usock_tcp_destroy (struct udo_usock_tcp *usock)
{
	if (!usock)
		return;

	close(usock->fd);

	if (usock->server)
		unlink(usock->addr.sun_path);

	if (usock->free) {
		free(usock);
	} else {
		memset(usock, 0, sizeof(struct udo_usock_tcp));
		usock->fd = -1;
	}
}

/******************************************
 * End of udo_usock_tcp_destroy functions *
 ******************************************/


/*****************************************************
 * Start of non struct udo_usock_tcp param functions *
 *****************************************************/

int
udo_usock_tcp_get_sizeof (void)
{
	return sizeof(struct udo_usock_tcp);
}


ssize_t
udo_usock_tcp_recv_data (const int sock_fd,
                         void *data,
                         const size_t size,
                         const void *usock_info)
{
	ssize_t ret = 0;

	const int flags = (usock_info) ? *((const int*)usock_info) : 0;

	if (sock_fd < 0 || \
	    !data || \
	    !size)
	{
		return -1;
	}

	ret = recv(sock_fd, data, size, flags);
	if (errno == EINTR || errno == EAGAIN) {
		return -errno;
	} else if (ret == -1) {
		udo_log_error("recv: %s\n", strerror(errno));
		return -1;
	}

	return ret;
}


ssize_t
udo_usock_tcp_send_data (const int sock_fd,
                         const void *data,
                         const size_t size,
                         const void *usock_info)
{
	ssize_t ret = 0;

	const int flags = (usock_info) ? *((const int*)usock_info) : 0;

	if (sock_fd < 0 || \
	    !data || \
	    !size)
	{
		return -1;
	}

	ret = send(sock_fd, data, size, flags);
	if (errno == EINTR || errno == EAGAIN) {
		return -errno;
	} else if (ret == -1) {
		udo_log_error("send: %s\n", strerror(errno));
		return -1;
	}

	return ret;
}

/***************************************************
 * End of non struct udo_usock_tcp param functions *
 ***************************************************/
