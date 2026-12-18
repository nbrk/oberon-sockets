#define _GNU_SOURCE

#include ".obnc/BSDSockets.h"

#include <arpa/inet.h>
#include <errno.h>
#include <gc.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

#ifndef SOCK_CLOEXEC
#define SOCK_CLOEXEC 0
#endif

const int BSDSockets__AddressDesc_id;
const int *const BSDSockets__AddressDesc_ids[1] = {&BSDSockets__AddressDesc_id};
const OBNC_Td BSDSockets__AddressDesc_td = {BSDSockets__AddressDesc_ids, 1};

const int BSDSockets__SocketDesc_id;
const int *const BSDSockets__SocketDesc_ids[1] = {&BSDSockets__SocketDesc_id};
const OBNC_Td BSDSockets__SocketDesc_td = {BSDSockets__SocketDesc_ids, 1};

typedef char address_storage_must_hold_sockaddr_storage_[(sizeof(struct sockaddr_storage) <= sizeof(((BSDSockets__AddressDesc_ *) 0)->storage_)) ? 1 : -1];
typedef char sockets_constants_must_match_platform_[
	(AF_INET == BSDSockets__IPv4_ &&
	 AF_INET6 == BSDSockets__IPv6_ &&
	 SOCK_STREAM == BSDSockets__Stream_ &&
	 SOCK_DGRAM == BSDSockets__Datagram_ &&
	 EINVAL == BSDSockets__EINVAL_ &&
	 ENOSPC == BSDSockets__ENOSPC_) ? 1 : -1];

static char emptyBuffer_[1];

static int validFamily_(OBNC_INTEGER family_)
{
	return family_ == BSDSockets__AnyFamily_ ||
		family_ == BSDSockets__IPv4_ ||
		family_ == BSDSockets__IPv6_;
}

static int validSocketFamily_(OBNC_INTEGER family_)
{
	return family_ == BSDSockets__IPv4_ || family_ == BSDSockets__IPv6_;
}

static int validSocketType_(OBNC_INTEGER socketType_)
{
	return socketType_ == BSDSockets__Stream_ || socketType_ == BSDSockets__Datagram_;
}

static int nativeFamily_(OBNC_INTEGER family_)
{
	if (family_ == BSDSockets__IPv4_) {
		return AF_INET;
	}
	if (family_ == BSDSockets__IPv6_) {
		return AF_INET6;
	}
	return AF_UNSPEC;
}

static OBNC_INTEGER familyCode_(int nativeFamily_)
{
	if (nativeFamily_ == AF_INET) {
		return BSDSockets__IPv4_;
	}
	if (nativeFamily_ == AF_INET6) {
		return BSDSockets__IPv6_;
	}
	return BSDSockets__AnyFamily_;
}

static void setCode_(OBNC_INTEGER *code_, int value_)
{
	if (code_ != NULL) {
		*code_ = (OBNC_INTEGER) value_;
	}
}

static int isOpen_(BSDSockets__Socket_ socket_)
{
	return socket_ != NULL && ! socket_->closed_ && socket_->fd_ >= 0;
}

static const char *sendBuffer_(const char buffer_[], OBNC_INTEGER count_, OBNC_INTEGER offset_)
{
	return count_ == 0 ? emptyBuffer_ : buffer_ + offset_;
}

static char *recvBuffer_(char buffer_[], OBNC_INTEGER bufferLen_)
{
	return bufferLen_ == 0 ? emptyBuffer_ : buffer_;
}

static BSDSockets__Address_ newAddress_(void)
{
	struct BSDSockets__AddressDesc_Heap *heap_;

	heap_ = (struct BSDSockets__AddressDesc_Heap *) OBNC_Allocate(sizeof *heap_, OBNC_REGULAR_ALLOC);
	if (heap_ == NULL) {
		return NULL;
	}
	memset(heap_, 0, sizeof *heap_);
	heap_->td = &BSDSockets__AddressDesc_td;
	heap_->fields.len_ = 0;
	heap_->fields.family_ = (OBNC_INTEGER) AF_UNSPEC;
	return &heap_->fields;
}

static void socketFinalizer_(void *object_, void *clientData_)
{
	struct BSDSockets__SocketDesc_Heap *heap_;
	BSDSockets__Socket_ socket_;

	(void) clientData_;
	heap_ = (struct BSDSockets__SocketDesc_Heap *) object_;
	socket_ = &heap_->fields;
	if (! socket_->closed_ && socket_->fd_ >= 0) {
		(void) close((int) socket_->fd_);
		socket_->closed_ = 1;
		socket_->fd_ = -1;
	}
}

static BSDSockets__Socket_ newSocketDescription_(void)
{
	struct BSDSockets__SocketDesc_Heap *heap_;
	GC_finalization_proc oldFinalizer_;
	void *oldClientData_;

	heap_ = (struct BSDSockets__SocketDesc_Heap *) OBNC_Allocate(sizeof *heap_, OBNC_REGULAR_ALLOC);
	if (heap_ == NULL) {
		return NULL;
	}
	memset(heap_, 0, sizeof *heap_);
	heap_->td = &BSDSockets__SocketDesc_td;
	heap_->fields.fd_ = -1;
	heap_->fields.family_ = (OBNC_INTEGER) AF_UNSPEC;
	heap_->fields.socketType_ = 0;
	heap_->fields.closed_ = 1;
	GC_register_finalizer(heap_, socketFinalizer_, NULL, &oldFinalizer_, &oldClientData_);
	return &heap_->fields;
}

static int copyCString_(char destination_[], size_t capacity_, const char source_[], OBNC_INTEGER sourceLen_)
{
	size_t i_;

	if (destination_ == NULL || capacity_ == 0 || source_ == NULL) {
		return 1;
	}
	i_ = 0;
	while (i_ < (size_t) sourceLen_ && source_[i_] != '\0') {
		i_++;
	}
	if (i_ >= capacity_) {
		return 1;
	}
	memcpy(destination_, source_, i_);
	destination_[i_] = '\0';
	return 0;
}

static int copySockaddrToAddress_(const struct sockaddr_storage *storage_, socklen_t length_, BSDSockets__Address_ *address_)
{
	BSDSockets__Address_ result_;

	if (address_ == NULL || storage_ == NULL) {
		return 1;
	}
	if (length_ > (socklen_t) sizeof(((BSDSockets__AddressDesc_ *) 0)->storage_)) {
		length_ = (socklen_t) sizeof(((BSDSockets__AddressDesc_ *) 0)->storage_);
	}
	result_ = newAddress_();
	if (result_ == NULL) {
		return 1;
	}
	memcpy(result_->storage_, storage_, (size_t) length_);
	result_->len_ = (OBNC_INTEGER) length_;
	result_->family_ = familyCode_((int) storage_->ss_family);
	*address_ = result_;
	return 0;
}

BSDSockets__Socket_ BSDSockets__NewSocket_(OBNC_INTEGER family_, OBNC_INTEGER socketType_, OBNC_INTEGER *code_)
{
	BSDSockets__Socket_ socket_;
	int descriptor_;
	int nativeType_;
	int savedErrno_;

	socket_ = NULL;
	if (! validSocketFamily_(family_) || ! validSocketType_(socketType_)) {
		setCode_(code_, EINVAL);
		return NULL;
	}

	nativeType_ = socketType_ == BSDSockets__Stream_ ? SOCK_STREAM : SOCK_DGRAM;
	descriptor_ = socket(nativeFamily_(family_), nativeType_ | SOCK_CLOEXEC, 0);
	savedErrno_ = errno;
	if (descriptor_ < 0) {
		setCode_(code_, savedErrno_);
		return NULL;
	}

	socket_ = newSocketDescription_();
	if (socket_ == NULL) {
		(void) close(descriptor_);
		setCode_(code_, ENOMEM);
		return NULL;
	}
	socket_->fd_ = descriptor_;
	socket_->family_ = family_;
	socket_->socketType_ = socketType_;
	socket_->closed_ = 0;
	setCode_(code_, 0);
	return socket_;
}

void BSDSockets__Bind_(BSDSockets__Socket_ socket_, BSDSockets__Address_ address_, OBNC_INTEGER *code_)
{
	int result_;
	int savedErrno_;

	if (! isOpen_(socket_) || address_ == NULL || address_->len_ <= 0 ||
	    address_->len_ > (OBNC_INTEGER) sizeof address_->storage_) {
		setCode_(code_, EINVAL);
		return;
	}
	result_ = bind((int) socket_->fd_, (const struct sockaddr *) address_->storage_, (socklen_t) address_->len_);
	savedErrno_ = errno;
	setCode_(code_, result_ == 0 ? 0 : savedErrno_);
}

void BSDSockets__Listen_(BSDSockets__Socket_ socket_, OBNC_INTEGER backlog_, OBNC_INTEGER *code_)
{
	int result_;
	int savedErrno_;

	if (! isOpen_(socket_) || backlog_ < 0) {
		setCode_(code_, EINVAL);
		return;
	}
	result_ = listen((int) socket_->fd_, (int) backlog_);
	savedErrno_ = errno;
	setCode_(code_, result_ == 0 ? 0 : savedErrno_);
}

BSDSockets__Socket_ BSDSockets__Accept_(BSDSockets__Socket_ socket_, BSDSockets__Address_ *address_, OBNC_INTEGER *code_)
{
	struct sockaddr_storage peer_;
	socklen_t peerLength_;
	BSDSockets__Address_ peerAddress_;
	BSDSockets__Socket_ accepted_;
	int descriptor_;
	int savedErrno_;

	if (address_ != NULL) {
		*address_ = NULL;
	}
	if (! isOpen_(socket_)) {
		setCode_(code_, EINVAL);
		return NULL;
	}

	do {
		memset(&peer_, 0, sizeof peer_);
		peerLength_ = (socklen_t) sizeof peer_;
		descriptor_ = accept4((int) socket_->fd_,
			address_ != NULL ? (struct sockaddr *) &peer_ : NULL,
			address_ != NULL ? &peerLength_ : NULL,
			SOCK_CLOEXEC);
		savedErrno_ = errno;
	} while (descriptor_ < 0 && savedErrno_ == EINTR);

	if (descriptor_ < 0) {
		setCode_(code_, savedErrno_);
		return NULL;
	}

	peerAddress_ = NULL;
	if (address_ != NULL) {
		if (copySockaddrToAddress_(&peer_, peerLength_, &peerAddress_) != 0) {
			(void) close(descriptor_);
			setCode_(code_, ENOMEM);
			return NULL;
		}
	}

	accepted_ = newSocketDescription_();
	if (accepted_ == NULL) {
		(void) close(descriptor_);
		setCode_(code_, ENOMEM);
		return NULL;
	}
	accepted_->fd_ = descriptor_;
	accepted_->family_ = address_ != NULL ? familyCode_((int) peer_.ss_family) : socket_->family_;
	accepted_->socketType_ = socket_->socketType_;
	accepted_->closed_ = 0;
	if (address_ != NULL) {
		*address_ = peerAddress_;
	}
	setCode_(code_, 0);
	return accepted_;
}

void BSDSockets__Connect_(BSDSockets__Socket_ socket_, BSDSockets__Address_ address_, OBNC_INTEGER *code_)
{
	int result_;
	int savedErrno_;

	if (! isOpen_(socket_) || address_ == NULL || address_->len_ <= 0 ||
	    address_->len_ > (OBNC_INTEGER) sizeof address_->storage_) {
		setCode_(code_, EINVAL);
		return;
	}
	result_ = connect((int) socket_->fd_, (const struct sockaddr *) address_->storage_, (socklen_t) address_->len_);
	savedErrno_ = errno;
	setCode_(code_, result_ == 0 ? 0 : savedErrno_);
}

void BSDSockets__Send_(BSDSockets__Socket_ socket_, const char buffer_[], OBNC_INTEGER buffer_len, OBNC_INTEGER count_, OBNC_INTEGER offset_, OBNC_INTEGER *sent_, OBNC_INTEGER *code_)
{
	ssize_t result_;
	int savedErrno_;

	if (sent_ != NULL) {
		*sent_ = 0;
	}
	if (! isOpen_(socket_) || count_ < 0 || offset_ < 0 || offset_ > buffer_len ||
	    count_ > buffer_len - offset_ || (count_ > 0 && buffer_ == NULL)) {
		setCode_(code_, EINVAL);
		return;
	}

	do {
		result_ = send((int) socket_->fd_, sendBuffer_(buffer_, count_, offset_), (size_t) count_, MSG_NOSIGNAL);
		savedErrno_ = errno;
	} while (result_ < 0 && savedErrno_ == EINTR);

	if (result_ < 0) {
		setCode_(code_, savedErrno_);
		return;
	}
	if (sent_ != NULL) {
		*sent_ = (OBNC_INTEGER) result_;
	}
	setCode_(code_, 0);
}

void BSDSockets__Recv_(BSDSockets__Socket_ socket_, char buffer_[], OBNC_INTEGER buffer_len, OBNC_INTEGER *received_, OBNC_INTEGER *code_)
{
	ssize_t result_;
	int savedErrno_;

	if (received_ != NULL) {
		*received_ = 0;
	}
	if (! isOpen_(socket_) || buffer_len < 0 || (buffer_len > 0 && buffer_ == NULL)) {
		setCode_(code_, EINVAL);
		return;
	}

	do {
		result_ = recv((int) socket_->fd_, recvBuffer_(buffer_, buffer_len), (size_t) buffer_len, 0);
		savedErrno_ = errno;
	} while (result_ < 0 && savedErrno_ == EINTR);

	if (result_ < 0) {
		setCode_(code_, savedErrno_);
		return;
	}
	if (received_ != NULL) {
		*received_ = (OBNC_INTEGER) result_;
	}
	setCode_(code_, 0);
}

void BSDSockets__SendTo_(BSDSockets__Socket_ socket_, const char buffer_[], OBNC_INTEGER buffer_len, OBNC_INTEGER count_, OBNC_INTEGER offset_, BSDSockets__Address_ address_, OBNC_INTEGER *sent_, OBNC_INTEGER *code_)
{
	ssize_t result_;
	int savedErrno_;

	if (sent_ != NULL) {
		*sent_ = 0;
	}
	if (! isOpen_(socket_) || address_ == NULL || address_->len_ <= 0 ||
	    address_->len_ > (OBNC_INTEGER) sizeof address_->storage_ || count_ < 0 || offset_ < 0 ||
	    offset_ > buffer_len || count_ > buffer_len - offset_ || (count_ > 0 && buffer_ == NULL)) {
		setCode_(code_, EINVAL);
		return;
	}

	do {
		result_ = sendto((int) socket_->fd_, sendBuffer_(buffer_, count_, offset_), (size_t) count_, MSG_NOSIGNAL,
			(const struct sockaddr *) address_->storage_, (socklen_t) address_->len_);
		savedErrno_ = errno;
	} while (result_ < 0 && savedErrno_ == EINTR);

	if (result_ < 0) {
		setCode_(code_, savedErrno_);
		return;
	}
	if (sent_ != NULL) {
		*sent_ = (OBNC_INTEGER) result_;
	}
	setCode_(code_, 0);
}

void BSDSockets__RecvFrom_(BSDSockets__Socket_ socket_, char buffer_[], OBNC_INTEGER buffer_len, BSDSockets__Address_ *address_, OBNC_INTEGER *received_, OBNC_INTEGER *code_)
{
	struct sockaddr_storage peer_;
	socklen_t peerLength_;
	ssize_t result_;
	int savedErrno_;

	if (address_ != NULL) {
		*address_ = NULL;
	}
	if (received_ != NULL) {
		*received_ = 0;
	}
	if (! isOpen_(socket_) || buffer_len < 0 || (buffer_len > 0 && buffer_ == NULL)) {
		setCode_(code_, EINVAL);
		return;
	}

	do {
		memset(&peer_, 0, sizeof peer_);
		peerLength_ = (socklen_t) sizeof peer_;
		result_ = recvfrom((int) socket_->fd_, recvBuffer_(buffer_, buffer_len), (size_t) buffer_len, 0,
			address_ != NULL ? (struct sockaddr *) &peer_ : NULL,
			address_ != NULL ? &peerLength_ : NULL);
		savedErrno_ = errno;
	} while (result_ < 0 && savedErrno_ == EINTR);

	if (result_ < 0) {
		setCode_(code_, savedErrno_);
		return;
	}
	if (address_ != NULL) {
		if (copySockaddrToAddress_(&peer_, peerLength_, address_) != 0) {
			setCode_(code_, ENOMEM);
			return;
		}
	}
	if (received_ != NULL) {
		*received_ = (OBNC_INTEGER) result_;
	}
	setCode_(code_, 0);
}

void BSDSockets__Shutdown_(BSDSockets__Socket_ socket_, OBNC_INTEGER how_, OBNC_INTEGER *code_)
{
	int nativeHow_;
	int result_;
	int savedErrno_;

	if (! isOpen_(socket_)) {
		setCode_(code_, EINVAL);
		return;
	}
	if (how_ == BSDSockets__Read_) {
		nativeHow_ = SHUT_RD;
	} else if (how_ == BSDSockets__Write_) {
		nativeHow_ = SHUT_WR;
	} else if (how_ == BSDSockets__Both_) {
		nativeHow_ = SHUT_RDWR;
	} else {
		setCode_(code_, EINVAL);
		return;
	}
	result_ = shutdown((int) socket_->fd_, nativeHow_);
	savedErrno_ = errno;
	setCode_(code_, result_ == 0 ? 0 : savedErrno_);
}

void BSDSockets__Close_(BSDSockets__Socket_ socket_, OBNC_INTEGER *code_)
{
	int result_;
	int savedErrno_;

	if (socket_ == NULL || socket_->closed_) {
		setCode_(code_, 0);
		return;
	}

	result_ = close((int) socket_->fd_);
	savedErrno_ = errno;
	socket_->closed_ = 1;
	socket_->fd_ = -1;
	setCode_(code_, result_ == 0 ? 0 : savedErrno_);
}

void BSDSockets__SetReuseAddress_(BSDSockets__Socket_ socket_, OBNC_INTEGER *code_)
{
	int option_;
	int result_;
	int savedErrno_;

	if (! isOpen_(socket_)) {
		setCode_(code_, EINVAL);
		return;
	}
	option_ = 1;
	result_ = setsockopt((int) socket_->fd_, SOL_SOCKET, SO_REUSEADDR, &option_, (socklen_t) sizeof option_);
	savedErrno_ = errno;
	setCode_(code_, result_ == 0 ? 0 : savedErrno_);
}

OBNC_INTEGER BSDSockets__SocketType_(BSDSockets__Socket_ socket_)
{
	if (socket_ == NULL) {
		return 0;
	}
	return socket_->socketType_;
}

void BSDSockets__LocalAddress_(BSDSockets__Socket_ socket_, BSDSockets__Address_ *address_, OBNC_INTEGER *code_)
{
	struct sockaddr_storage local_;
	socklen_t localLength_;
	int result_;
	int savedErrno_;

	if (address_ != NULL) {
		*address_ = NULL;
	}
	if (! isOpen_(socket_) || address_ == NULL) {
		setCode_(code_, EINVAL);
		return;
	}

	memset(&local_, 0, sizeof local_);
	localLength_ = (socklen_t) sizeof local_;
	result_ = getsockname((int) socket_->fd_, (struct sockaddr *) &local_, &localLength_);
	savedErrno_ = errno;
	if (result_ != 0) {
		setCode_(code_, savedErrno_);
		return;
	}
	if (copySockaddrToAddress_(&local_, localLength_, address_) != 0) {
		setCode_(code_, ENOMEM);
		return;
	}
	setCode_(code_, 0);
}

void BSDSockets__ParseAddress_(const char host_[], OBNC_INTEGER host_len, OBNC_INTEGER port_, BSDSockets__Address_ *address_, OBNC_INTEGER *code_)
{
	char host[INET6_ADDRSTRLEN];
	struct sockaddr_in ipv4_;
	struct sockaddr_in6 ipv6_;
	BSDSockets__Address_ result_;

	if (address_ != NULL) {
		*address_ = NULL;
	}
	if (address_ == NULL || port_ < 0 || port_ > 65535 || host_ == NULL || host_len <= 0) {
		setCode_(code_, EINVAL);
		return;
	}
	if (copyCString_(host, sizeof host, host_, host_len) != 0 || host[0] == '\0') {
		setCode_(code_, EINVAL);
		return;
	}

	memset(&ipv4_, 0, sizeof ipv4_);
	if (inet_pton(AF_INET, host, &ipv4_.sin_addr) == 1) {
		ipv4_.sin_family = AF_INET;
		ipv4_.sin_port = htons((uint16_t) port_);
		result_ = newAddress_();
		if (result_ == NULL) {
			setCode_(code_, ENOMEM);
			return;
		}
		memset(result_->storage_, 0, sizeof result_->storage_);
		memcpy(result_->storage_, &ipv4_, sizeof ipv4_);
		result_->len_ = (OBNC_INTEGER) sizeof ipv4_;
		result_->family_ = BSDSockets__IPv4_;
		*address_ = result_;
		setCode_(code_, 0);
		return;
	}

	memset(&ipv6_, 0, sizeof ipv6_);
	if (inet_pton(AF_INET6, host, &ipv6_.sin6_addr) == 1) {
		ipv6_.sin6_family = AF_INET6;
		ipv6_.sin6_port = htons((uint16_t) port_);
		result_ = newAddress_();
		if (result_ == NULL) {
			setCode_(code_, ENOMEM);
			return;
		}
		memset(result_->storage_, 0, sizeof result_->storage_);
		memcpy(result_->storage_, &ipv6_, sizeof ipv6_);
		result_->len_ = (OBNC_INTEGER) sizeof ipv6_;
		result_->family_ = BSDSockets__IPv6_;
		*address_ = result_;
		setCode_(code_, 0);
		return;
	}
	setCode_(code_, EINVAL);
}

void BSDSockets__ResolveAddress_(const char host_[], OBNC_INTEGER host_len, OBNC_INTEGER port_, OBNC_INTEGER family_, BSDSockets__Address_ *address_, OBNC_INTEGER *code_)
{
	char host[1025];
	char service[16];
	struct addrinfo hints_;
	struct addrinfo *results_;
	struct addrinfo *entry_;
	BSDSockets__Address_ result_;
	int gai_;

	if (address_ != NULL) {
		*address_ = NULL;
	}
	if (address_ == NULL || port_ < 0 || port_ > 65535 || host_ == NULL || host_len <= 0 || ! validFamily_(family_)) {
		setCode_(code_, EINVAL);
		return;
	}
	if (copyCString_(host, sizeof host, host_, host_len) != 0 || host[0] == '\0') {
		setCode_(code_, EINVAL);
		return;
	}
	if (snprintf(service, sizeof service, "%u", (unsigned) port_) < 0) {
		setCode_(code_, EINVAL);
		return;
	}

	memset(&hints_, 0, sizeof hints_);
	hints_.ai_family = family_ == BSDSockets__AnyFamily_ ? AF_UNSPEC : nativeFamily_(family_);
	hints_.ai_socktype = 0;
	hints_.ai_protocol = 0;
	results_ = NULL;
	gai_ = getaddrinfo(host, service, &hints_, &results_);
	if (gai_ != 0) {
		setCode_(code_, gai_);
		return;
	}

	for (entry_ = results_; entry_ != NULL; entry_ = entry_->ai_next) {
		if (entry_->ai_family != AF_INET && entry_->ai_family != AF_INET6) {
			continue;
		}
		if (family_ != BSDSockets__AnyFamily_ && entry_->ai_family != nativeFamily_(family_)) {
			continue;
		}
		if (entry_->ai_addrlen > (socklen_t) sizeof result_->storage_) {
			continue;
		}
		result_ = newAddress_();
		if (result_ == NULL) {
			freeaddrinfo(results_);
			setCode_(code_, ENOMEM);
			return;
		}
		memset(result_->storage_, 0, sizeof result_->storage_);
		memcpy(result_->storage_, entry_->ai_addr, (size_t) entry_->ai_addrlen);
		result_->len_ = (OBNC_INTEGER) entry_->ai_addrlen;
		result_->family_ = entry_->ai_family == AF_INET ? BSDSockets__IPv4_ : BSDSockets__IPv6_;
		freeaddrinfo(results_);
		*address_ = result_;
		setCode_(code_, 0);
		return;
	}
	freeaddrinfo(results_);
	setCode_(code_, EAI_NONAME);
}

void BSDSockets__FormatAddress_(BSDSockets__Address_ address_, char buffer_[], OBNC_INTEGER buffer_len, OBNC_INTEGER *code_)
{
	char host[INET6_ADDRSTRLEN];
	char formatted[INET6_ADDRSTRLEN + 16];
	struct sockaddr_in ipv4_;
	struct sockaddr_in6 ipv6_;
	OBNC_INTEGER port_;
	int required_;
	int family_;

	if (buffer_ != NULL && buffer_len > 0) {
		buffer_[0] = '\0';
	}
	if (address_ == NULL ||
	    (address_->family_ != BSDSockets__IPv4_ && address_->family_ != BSDSockets__IPv6_)) {
		setCode_(code_, EINVAL);
		return;
	}
	if (buffer_ == NULL || buffer_len <= 0) {
		setCode_(code_, ENOSPC);
		return;
	}

	family_ = nativeFamily_(address_->family_);
	if (family_ == AF_INET) {
		memset(&ipv4_, 0, sizeof ipv4_);
		memcpy(&ipv4_, address_->storage_, sizeof ipv4_);
		port_ = (OBNC_INTEGER) ntohs(ipv4_.sin_port);
		if (inet_ntop(AF_INET, &ipv4_.sin_addr, host, sizeof host) == NULL) {
			setCode_(code_, EINVAL);
			return;
		}
		required_ = snprintf(formatted, sizeof formatted, "%s:%d", host, (int) port_);
	} else {
		memset(&ipv6_, 0, sizeof ipv6_);
		memcpy(&ipv6_, address_->storage_, sizeof ipv6_);
		port_ = (OBNC_INTEGER) ntohs(ipv6_.sin6_port);
		if (inet_ntop(AF_INET6, &ipv6_.sin6_addr, host, sizeof host) == NULL) {
			setCode_(code_, EINVAL);
			return;
		}
		required_ = snprintf(formatted, sizeof formatted, "[%s]:%d", host, (int) port_);
	}
	if (required_ < 0) {
		setCode_(code_, EINVAL);
		return;
	}
	if (required_ >= buffer_len) {
		setCode_(code_, ENOSPC);
		return;
	}
	memcpy(buffer_, formatted, (size_t) required_ + 1);
	setCode_(code_, 0);
}

void BSDSockets__Init(void)
{
}
