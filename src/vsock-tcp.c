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
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <linux/vm_sockets.h>

#include "log.h"
#include "macros.h"

#include "vsock-tcp.h"

/*
 * @brief Structure defining UDO VM Socket TCP context.
 *
 * @member err  - Stores information about the error that occured
 *                for the given context and may later be retrieved
 *                by caller.
 * @member free - If structure allocated with calloc(3) member will be
 *                set to true. So that the api knows to call free(3) when
 *                destroying the context.
 * @member fd   - File descriptor to the open VM socket.
 * @member vcid - VM Context Identifier.
 * @member port - Network port number to connect(2) to or accept(2) from.
 * @member addr - Stores byte information about the VM socket context.
 *                Is used for client connect(2) and server accept(2).
 */
struct udo_vsock_tcp
{
	struct udo_log_error_struct err;
	uint8_t                     free;
	int                         fd;
	uint32_t                    vcid;
	int                         port;
	struct sockaddr_vm          addr;
};


/*****************************************
 * Start of global to C source functions *
 *****************************************/

static uint32_t
p_vsock_get_local_vcid (void)
{
	uint32_t vcid = 0;

	int fd = -1, err = -1;

	fd = open("/dev/vsock", O_RDONLY);
	if (fd == -1) {
		udo_log_error("open('/dev/vsock'): %s\n", strerror(errno));
		return UINT32_MAX;
	}

	err = ioctl(fd, IOCTL_VM_SOCKETS_GET_LOCAL_CID, &vcid);
	if (err == -1 || vcid == UINT32_MAX) {
		close(fd);
		udo_log_error("ioctl: %s\n", strerror(errno));
		return UINT32_MAX;
	}

	close(fd);

	return vcid;
}


static int
p_set_sock_opts (struct udo_vsock_tcp *sock,
                 const int sock_fd)
{
	int err = -1;

	const int enable = 1;

	err = setsockopt(sock_fd, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(int));
	if (err == -1) {
		udo_log_set_error(sock, errno, "setsockopt: %s", strerror(errno));
		close(sock_fd);
		return -1;
	}

	return sock_fd;
}


static struct udo_vsock_tcp *
p_create_vsock (struct udo_vsock_tcp *p_vsock,
                const void *p_vsock_info,
                const uint8_t server)
{
	int err = -1;

	struct udo_vsock_tcp *vsock = p_vsock;

	const struct udo_vsock_tcp_create_info {  
		uint32_t vcid;
		int      port;
	} *vsock_info = p_vsock_info;

	if (!vsock) {
		vsock = calloc(1, sizeof(struct udo_vsock_tcp));
		if (!vsock) {
			udo_log_error("calloc: %s\n", strerror(errno));
			return NULL;
		}

		vsock->free = true;
	}

	vsock->fd = socket(AF_VSOCK, SOCK_STREAM, 0);
	if (vsock->fd == -1) {
		udo_vsock_tcp_destroy(vsock);
		return NULL;
	}

	err = p_set_sock_opts(vsock, vsock->fd);
	if (err == -1) {
		udo_log_error("%s\n", udo_log_get_error(vsock));
		udo_vsock_tcp_destroy(vsock);
		return NULL;
	}

	vsock->port = vsock_info->port;
	vsock->vcid = (server && vsock_info->vcid != 1) ? \
		p_vsock_get_local_vcid() : vsock_info->vcid;

	vsock->addr.svm_family = AF_VSOCK;
	vsock->addr.svm_reserved1 = 0;
	vsock->addr.svm_port = vsock_info->port;
	vsock->addr.svm_cid = vsock->vcid;

	return vsock;
}

/***************************************
 * End of global to C source functions *
 ***************************************/


/*******************************************
 * Start of udo_vsock_tcp_server functions *
 *******************************************/

struct udo_vsock_tcp *
udo_vsock_tcp_server_create (struct udo_vsock_tcp *p_vsock,
                             const void *p_vsock_info)
{
	int err = -1;

	struct udo_vsock_tcp *vsock = NULL;

	const struct udo_vsock_tcp_server_create_info *vsock_info = p_vsock_info;

	vsock = p_create_vsock(p_vsock, p_vsock_info, 1);
	if (!vsock)
		return NULL;

	err = bind(vsock->fd, (struct sockaddr*) &(vsock->addr),
			sizeof(struct sockaddr_vm));
	if (err == -1) {
		udo_log_error("bind: %s\n", strerror(errno));
		udo_vsock_tcp_destroy(vsock);
		return NULL;
	}

	err = listen(vsock->fd, vsock_info->connections);
	if (err == -1) {
		udo_log_error("listen: %s\n", strerror(errno));
		udo_vsock_tcp_destroy(vsock);
		return NULL;
	}

	return vsock;
}


int
udo_vsock_tcp_server_accept (struct udo_vsock_tcp *vsock,
                             struct sockaddr_vm *p_addr)
{
	int client_sock = -1;

	struct sockaddr_vm inaddr;
	struct sockaddr_vm *addr = NULL;

	socklen_t len = sizeof(struct sockaddr_vm);

	if (!vsock)
		return -1;

	addr = (p_addr) ? p_addr : &inaddr;
	client_sock = accept(vsock->fd, (struct sockaddr*)addr, &len);
	if (client_sock == -1) {
		udo_log_set_error(vsock, errno, "accept: %s", strerror(errno));
		return -1;
	}

	udo_log_info("[+] Connected client fd '%d' at '%lu:%u'\n",
	             client_sock, addr->svm_cid, ntohs(addr->svm_port));

	return client_sock;
}

/*****************************************
 * End of udo_vsock_tcp_server functions *
 *****************************************/


/*******************************************
 * Start of udo_vsock_tcp_client functions *
 *******************************************/

struct udo_vsock_tcp *
udo_vsock_tcp_client_create (struct udo_vsock_tcp *p_vsock,
                             const void *vsock_info)
{
	struct udo_vsock_tcp *vsock = NULL;

	vsock = p_create_vsock(p_vsock, vsock_info, 0);
	if (!vsock)
		return NULL;

	return vsock;
}


int
udo_vsock_tcp_client_connect (struct udo_vsock_tcp *vsock)
{
	int err = -1;

	if (!vsock)
		return -1;

	if (vsock->fd <= 0) {
		udo_log_set_error(vsock, UDO_LOG_ERR_INCORRECT_DATA, "");
		return -1;
	}

	err = connect(vsock->fd, (struct sockaddr*)&(vsock->addr),
			sizeof(struct sockaddr_vm));
	if (err == -1) {
		udo_log_set_error(vsock, errno, "connect: %s", strerror(errno));
		return -1;
	}

	udo_log_success("[+] Connected to <VM cid:port> '%lu:%d'\n",
	                vsock->vcid, vsock->port);

	return 0;
}


ssize_t
udo_vsock_tcp_client_send_data (struct udo_vsock_tcp *vsock,
                                const void *data,
                                const size_t size,
                                const void *vsock_info)
{
	if (!vsock)
		return -1;

	return udo_vsock_tcp_send_data(vsock->fd, data, size, vsock_info);
}

/*****************************************
 * End of udo_vsock_tcp_client functions *
 *****************************************/


/****************************************
 * Start of udo_vsock_tcp_get functions *
 ****************************************/

int
udo_vsock_tcp_get_fd (struct udo_vsock_tcp *vsock)
{
	if (!vsock)
		return -1;

	return vsock->fd;
}


uint32_t
udo_vsock_tcp_get_vcid (struct udo_vsock_tcp *vsock)
{
	if (!vsock)
		return UINT32_MAX;

	return vsock->vcid;
}


int
udo_vsock_tcp_get_port (struct udo_vsock_tcp *vsock)
{
	if (!vsock)
		return -1;

	return vsock->port;
}

/**************************************
 * End of udo_vsock_tcp_get functions *
 **************************************/


/********************************************
 * Start of udo_vsock_tcp_destroy functions *
 ********************************************/

void
udo_vsock_tcp_destroy (struct udo_vsock_tcp *vsock)
{
	if (!vsock)
		return;

	close(vsock->fd);

	if (vsock->free) {
		free(vsock);
	} else {
		memset(vsock, 0, sizeof(struct udo_vsock_tcp));
		vsock->fd = -1;
	}
}

/******************************************
 * End of udo_vsock_tcp_destroy functions *
 ******************************************/


/*****************************************************
 * Start of non struct udo_vsock_tcp param functions *
 *****************************************************/

UDO_STATIC_INLINE
uint8_t
p_check_errno (void)
{
	return errno == EINTR  || \
	       errno == EAGAIN || \
	       errno == EWOULDBLOCK;
}


int
udo_vsock_tcp_get_sizeof (void)
{
	return sizeof(struct udo_vsock_tcp);
}


uint32_t
udo_vsock_tcp_get_local_vcid (void)
{
	return p_vsock_get_local_vcid();
}


ssize_t
udo_vsock_tcp_recv_data (const int sock_fd,
                         void *data,
                         const size_t size,
                         const void *vsock_info)
{
	ssize_t ret = 0;

	const int flags = (vsock_info) ? *((const int*)vsock_info) : 0;

	if (sock_fd < 0 || \
	    !data || \
	    !size)
	{
		return -1;
	}

	ret = recv(sock_fd, data, size, flags);
	if (ret == -1) {
		if (p_check_errno()) {
			return -errno;
		} else {
			udo_log_error("recv: %s\n", strerror(errno));
			return -1;
		}
	}

	return ret;
}


ssize_t
udo_vsock_tcp_send_data (const int sock_fd,
                         const void *data,
                         const size_t size,
                         const void *vsock_info)
{
	ssize_t ret = 0;

	const int flags = (vsock_info) ? *((const int*)vsock_info) : 0;

	if (sock_fd < 0 || \
	    !data || \
	    !size)
	{
		return -1;
	}

	ret = send(sock_fd, data, size, flags);
	if (ret == -1) {
		if (p_check_errno()) {
			return -errno;
		} else {
			udo_log_error("send: %s\n", strerror(errno));
			return -1;
		}
	}

	return ret;
}

/***************************************************
 * End of non struct udo_vsock_tcp param functions *
 ***************************************************/
