/**
 * @file str_error.c System error messages
 *
 * Copyright (C) 2010 Creytiv.com
 */
#define _GNU_SOURCE 1
#define __EXTENSIONS__ 1
#include <string.h>
#include <re_types.h>
#include <re_fmt.h>
#if defined(WIN32) || defined(__WIN32__) || defined(__BORLANDC__)
#include <winsock2.h>
#endif


#if defined(WIN32) || defined(__WIN32__) || defined(__BORLANDC__)
/* Winsock error codes (WSAxxx, as returned by WSAGetLastError() and used
 * as errno on Windows). strerror() on most Windows compilers returns
 * "Unknown error" for them. */
static const char *winsock_error_str(int errnum)
{
	switch (errnum) {
	case WSAEINTR:
		return "Interrupted function call";
	case WSAEACCES:
		return "Permission denied";
	case WSAEFAULT:
		return "Bad address";
	case WSAEINVAL:
		return "Invalid argument";
	case WSAEMFILE:
		return "Too many open files";
	case WSAEWOULDBLOCK:
		return "Resource temporarily unavailable";
	case WSAEINPROGRESS:
		return "Operation now in progress";
	case WSAEALREADY:
		return "Operation already in progress";
	case WSAENOTSOCK:
		return "Socket operation on non-socket";
	case WSAEMSGSIZE:
		return "Message too long";
	case WSAEPROTONOSUPPORT:
		return "Protocol not supported";
	case WSAEOPNOTSUPP:
		return "Operation not supported";
	case WSAEAFNOSUPPORT:
		return "Address family not supported by protocol";
	case WSAEADDRINUSE:
		return "Address already in use";
	case WSAEADDRNOTAVAIL:
		return "Cannot assign requested address";
	case WSAENETDOWN:
		return "Network is down";
	case WSAENETUNREACH:
		return "Network is unreachable";
	case WSAENETRESET:
		return "Network dropped connection on reset";
	case WSAECONNABORTED:
		return "Software caused connection abort";
	case WSAECONNRESET:
		return "Connection reset by peer";
	case WSAENOBUFS:
		return "No buffer space available";
	case WSAEISCONN:
		return "Socket is already connected";
	case WSAENOTCONN:
		return "Socket is not connected";
	case WSAESHUTDOWN:
		return "Cannot send after socket shutdown";
	case WSAETIMEDOUT:
		return "TCP connection timed out";
	case WSAECONNREFUSED:
		return "TCP connection refused";
	case WSAEHOSTDOWN:
		return "Host is down";
	case WSAEHOSTUNREACH:
		return "No route to host";
	case WSASYSNOTREADY:
		return "Network subsystem is unavailable";
	case WSANOTINITIALISED:
		return "Winsock not initialized";
	case WSAHOST_NOT_FOUND:
		return "Host not found";
	case WSATRY_AGAIN:
		return "Non-authoritative host not found";
	case WSANO_RECOVERY:
		return "Non-recoverable name server error";
	default:
		return NULL;
	}
}


#else
static const char *winsock_error_str(int errnum)
{
	(void)errnum;
	return NULL;
}
#endif


/**
 * Look up an error message string corresponding to an error number.
 *
 * @param errnum Error Code
 * @param buf    Buffer for storing error message
 * @param sz     Buffer size
 *
 * @return Error message string
 */
const char *str_error(int errnum, char *buf, size_t sz)
{
	char *s = buf;

	if (!buf || !sz)
		return NULL;

	buf[0] = '\0';

	{
		const char *ws = winsock_error_str(errnum);
		if (ws) {
			strncpy(buf, ws, sz);
			buf[sz - 1] = '\0';
			return buf;
		}
	}

#ifdef HAVE_STRERROR_R

#ifdef __GLIBC__
	s = strerror_r(errnum, buf, sz);
#else
	(void)strerror_r(errnum, buf, sz);
	s = buf;
#endif

#elif defined (__BORLANDC__)
	switch (errnum)
	{
	case EAUTH:
		return "Authorization error";
	case ENODATA:
		return "No data available";
	case EPROTO:
		return "Protocol error";
	case EBADMSG:
		return "Bad message";
	case EOVERFLOW:
		return "Value too large for defined data type";
	case ELIBBAD:
		return "Error loading shared library";
	case EDESTADDRREQ:
		return "Destination address required";
	case ENOSR:
		return "No STREAM resources";
	case EKEYREJECTED:
		return "Key was rejected by service";

	case E_SIP_SESSION_CLOSED_BYE:
		return "End of call (BYE received)";
	case E_SIP_SESSION_CLOSED_CANCEL:
		return "End of call (CANCEL received)";
	case E_AUDIO_SOURCE_FILE_FOPEN_ERROR:
		return "Failed to open audio source file";
	case E_AUDIO_SOURCE_DEV_OPEN_ERROR:
		return "Failed to open audio source device";
	case E_AUDIO_OUTPUT_DEV_OPEN_ERROR:
		return "Failed to open audio output device";
	default:
		strncpy(buf, strerror(errnum), sz);
		buf[sz - 1] = '\0';
		{
			// this text can end up embedded directly in SIP protocol
			// text (see "%m" in re_fmt.h); strerror() is not
			// guaranteed to be free of characters (e.g. embedded
			// CR/LF) that would corrupt such use, so replace any
			// control characters with a space and trim what's left
			char *p;
			char code_buf[64];
			size_t len;
			for (p = buf; *p; p++) {
				if ((unsigned char)*p < 0x20) {
					*p = ' ';
				}
			}
			len = strlen(buf);
			while (len > 0 && buf[len - 1] == ' ') {
				buf[--len] = '\0';
			}
			// as strerror often returns meaningless "Unknown error"
			// - adding numeric code
			sprintf(code_buf, " (code %d)", errnum);
			if (sz - strlen(buf) > strlen(code_buf)) {
				strcat(buf, code_buf);
			}
		}
		s = buf;
		break;
	}
#elif defined (WIN32) & !defined (__MINGW32__)
	(void)strerror_s(buf, sz, errnum);
	s = buf;
#else
	/* fallback */
	(void)errnum;
	s = "unknown error";
	return s;
#endif

	buf[sz - 1] = '\0';

	return buf;
}
