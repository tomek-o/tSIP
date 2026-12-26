/**
 * @file sip/auth.c  SIP Authentication
 *
 * SHA-256 digest algorithm (RFC 7616, RFC 8760) ported from upstream
 * baresip/re (pull requests #1103, #1535).
 *
 * Copyright (C) 2010 Creytiv.com
 */
#include <string.h>
#include <stdarg.h>
#include <openssl/sha.h>
#include <re_types.h>
#include <re_mem.h>
#include <re_fmt.h>
#include <re_mbuf.h>
#include <re_uri.h>
#include <re_list.h>
#include <re_sa.h>
#include <re_sys.h>
#include <re_md5.h>
#include <re_httpauth.h>
#include <re_udp.h>
#include <re_msg.h>
#include <re_sip.h>
#include "sip.h"


struct sip_auth {
	struct list realml;
	sip_auth_h *authh;
	void *arg;
	bool ref;
	int err;
	uint32_t seq;	/* number of processed challenge message */
};


struct realm {
	struct le le;
	char *realm;
	char *nonce;
	char *qop;
	char *opaque;
	char *user;
	char *pass;
	char *algorithm;	/* NULL if not specified by server (MD5) */
	uint32_t nc;
	uint32_t seq;	/* message with the last accepted challenge */
	enum sip_hdrid hdr;
};


static int dummy_handler(char **user, char **pass, const char *rlm, void *arg)
{
	(void)user;
	(void)pass;
	(void)rlm;
	(void)arg;

	return EAUTH;
}


static void realm_destructor(void *arg)
{
	struct realm *realm = arg;

	list_unlink(&realm->le);
	mem_deref(realm->realm);
	mem_deref(realm->nonce);
	mem_deref(realm->qop);
	mem_deref(realm->opaque);
	mem_deref(realm->user);
	mem_deref(realm->pass);
	mem_deref(realm->algorithm);
}


static void auth_destructor(void *arg)
{
	struct sip_auth *auth = arg;

	if (auth->ref)
		mem_deref(auth->arg);

	list_flush(&auth->realml);
}


static int sha256_printf(uint8_t *md, const char *fmt, ...)
{
	struct mbuf mb;
	va_list ap;
	int err;

	mbuf_init(&mb);

	va_start(ap, fmt);
	err = mbuf_vprintf(&mb, fmt, ap);
	va_end(ap);

	if (!err)
		SHA256(mb.buf, mb.end, md);

	mbuf_reset(&mb);

	return err;
}


static bool is_sha256(const struct realm *realm)
{
	return realm->algorithm &&
		0 == str_casecmp(realm->algorithm, "sha-256");
}


/* digest buffer has to be at least SHA256_DIGEST_LENGTH long */
static int mkdigest(uint8_t *digest, size_t *size, const struct realm *realm,
		    const char *met, const char *uri, uint64_t cnonce)
{
	uint8_t ha1[SHA256_DIGEST_LENGTH], ha2[SHA256_DIGEST_LENGTH];
	int (*digest_printf)(uint8_t *md, const char *fmt, ...);
	size_t h_size;
	int err;

	if (is_sha256(realm)) {
		digest_printf = sha256_printf;
		h_size = SHA256_DIGEST_LENGTH;
	}
	else {
		digest_printf = md5_printf;
		h_size = MD5_SIZE;
	}
	*size = h_size;

	err = digest_printf(ha1, "%s:%s:%s",
			    realm->user, realm->realm, realm->pass);
	if (err)
		return err;

	err = digest_printf(ha2, "%s:%s", met, uri);
	if (err)
		return err;

	if (realm->qop)
		return digest_printf(digest, "%w:%s:%08x:%016llx:auth:%w",
				     ha1, h_size,
				     realm->nonce,
				     realm->nc,
				     cnonce,
				     ha2, h_size);
	else
		return digest_printf(digest, "%w:%s:%w",
				     ha1, h_size,
				     realm->nonce,
				     ha2, h_size);
}


static bool cmp_handler(struct le *le, void *arg)
{
	struct realm *realm = le->data;
	struct pl *chrealm = arg;

	/* handle multiple authenticate headers with equal realm value */
	if (realm->nc == 1)
		return false;

	return 0 == pl_strcasecmp(chrealm, realm->realm);
}


static bool is_supported(const struct pl *algorithm)
{
	return !pl_isset(algorithm) ||
		0 == pl_strcasecmp(algorithm, "md5") ||
		0 == pl_strcasecmp(algorithm, "sha-256");
}


/*
 * Challenge for this realm was already accepted from the current message with
 * another algorithm: server offers alternatives, listed in preference order
 * (RFC 8760), only the first supported one is answered
 */
static bool is_alternative(const struct sip_auth *auth, enum sip_hdrid hdr,
			   const struct httpauth_digest_chall *ch)
{
	struct le *le;

	for (le = auth->realml.head; le; le = le->next) {

		const struct realm *realm = le->data;
		const char *alg = realm->algorithm ? realm->algorithm : "md5";

		if (realm->seq != auth->seq || realm->hdr != hdr ||
		    pl_strcasecmp(&ch->realm, realm->realm))
			continue;

		if (pl_isset(&ch->algorithm) ?
		    pl_strcasecmp(&ch->algorithm, alg) :
		    str_casecmp(alg, "md5"))
			return true;
	}

	return false;
}


/* Stops at a realm for which no offered algorithm is supported */
static bool unsupported_handler(const struct sip_hdr *hdr,
				const struct sip_msg *msg, void *arg)
{
	struct httpauth_digest_chall ch;
	struct sip_auth *auth = arg;
	struct le *le;
	(void)msg;

	if (httpauth_digest_challenge_decode(&ch, &hdr->val) ||
	    is_supported(&ch.algorithm))
		return false;

	for (le = auth->realml.head; le; le = le->next) {

		const struct realm *realm = le->data;

		if (realm->seq == auth->seq && realm->hdr == hdr->id &&
		    0 == pl_strcasecmp(&ch.realm, realm->realm))
			return false;
	}

	auth->err = ENOSYS;

	return true;
}


static bool auth_handler(const struct sip_hdr *hdr, const struct sip_msg *msg,
			 void *arg)
{
	struct httpauth_digest_chall ch;
	struct sip_auth *auth = arg;
	struct realm *realm = NULL;
	int err;
	(void)msg;

	if (httpauth_digest_challenge_decode(&ch, &hdr->val)) {
		err = EBADMSG;
		goto out;
	}

	/* unsupported algorithms are checked after all challenges */
	if (!is_supported(&ch.algorithm) || is_alternative(auth, hdr->id, &ch))
		return false;

	realm = list_ledata(list_apply(&auth->realml, true, cmp_handler,
				       &ch.realm));
	if (!realm) {
		realm = mem_zalloc(sizeof(*realm), realm_destructor);
		if (!realm) {
			err = ENOMEM;
			goto out;
		}

		list_append(&auth->realml, &realm->le, realm);

		err = pl_strdup(&realm->realm, &ch.realm);
		if (err)
			goto out;

		err = auth->authh(&realm->user, &realm->pass,
				  realm->realm, auth->arg);
		if (err)
			goto out;
	}
	else {
#if 0
		if (!pl_isset(&ch.stale) || pl_strcasecmp(&ch.stale, "true")) {
			err = EAUTH;
			goto out;
		}
#else
		//TODO: change this back; fix for problem with other device not returning stale=TRUE
		/** \todo change this back; fix for problem with other device not returning stale=TRUE */
#endif
		realm->nonce  = mem_deref(realm->nonce);
		realm->qop    = mem_deref(realm->qop);
		realm->opaque = mem_deref(realm->opaque);
		realm->algorithm = mem_deref(realm->algorithm);
	}

	realm->hdr = hdr->id;
	realm->nc  = 1;
	realm->seq = auth->seq;

	err = pl_strdup(&realm->nonce, &ch.nonce);

	if (pl_isset(&ch.qop))
		err |= pl_strdup(&realm->qop, &ch.qop);

	if (pl_isset(&ch.opaque))
		err |= pl_strdup(&realm->opaque, &ch.opaque);

	if (pl_isset(&ch.algorithm))
		err |= pl_strdup(&realm->algorithm, &ch.algorithm);

 out:
	if (err) {
		mem_deref(realm);
		auth->err = err;
		return true;
	}

	return false;
}


/**
 * Update a SIP authentication state from a SIP message
 *
 * @param auth SIP Authentication state
 * @param msg  SIP Message
 *
 * @return 0 if success, otherwise errorcode
 */
int sip_auth_authenticate(struct sip_auth *auth, const struct sip_msg *msg)
{
	if (!auth || !msg)
		return EINVAL;

	++auth->seq;

	if (sip_msg_hdr_apply(msg, true, SIP_HDR_WWW_AUTHENTICATE,
			      auth_handler, auth))
		return auth->err;

	if (sip_msg_hdr_apply(msg, true, SIP_HDR_PROXY_AUTHENTICATE,
			      auth_handler, auth))
		return auth->err;

	if (sip_msg_hdr_apply(msg, true, SIP_HDR_WWW_AUTHENTICATE,
			      unsupported_handler, auth))
		return auth->err;

	if (sip_msg_hdr_apply(msg, true, SIP_HDR_PROXY_AUTHENTICATE,
			      unsupported_handler, auth))
		return auth->err;

	return 0;
}


int sip_auth_encode(struct mbuf *mb, struct sip_auth *auth, const char *met,
		    const char *uri)
{
	struct le *le;
	int err = 0;

	if (!mb || !auth || !met || !uri)
		return EINVAL;

	for (le = auth->realml.head; le; le = le->next) {

		const uint64_t cnonce = rand_u64();
		struct realm *realm = le->data;
		uint8_t digest[SHA256_DIGEST_LENGTH];
		size_t size;

		err = mkdigest(digest, &size, realm, met, uri, cnonce);
		if (err)
			break;

		switch (realm->hdr) {

		case SIP_HDR_WWW_AUTHENTICATE:
			err = mbuf_write_str(mb, "Authorization: ");
			break;

		case SIP_HDR_PROXY_AUTHENTICATE:
			err = mbuf_write_str(mb, "Proxy-Authorization: ");
			break;

		default:
			continue;
		}

		err |= mbuf_printf(mb, "Digest username=\"%s\"", realm->user);
		err |= mbuf_printf(mb, ", realm=\"%s\"", realm->realm);
		err |= mbuf_printf(mb, ", nonce=\"%s\"", realm->nonce);
		err |= mbuf_printf(mb, ", uri=\"%s\"", uri);
		err |= mbuf_printf(mb, ", response=\"%w\"",
				   digest, size);

		if (realm->opaque)
			err |= mbuf_printf(mb, ", opaque=\"%s\"",
					   realm->opaque);

		if (realm->qop) {
			err |= mbuf_printf(mb, ", cnonce=\"%016llx\"", cnonce);
			err |= mbuf_write_str(mb, ", qop=auth");
			err |= mbuf_printf(mb, ", nc=%08x", realm->nc);
		}

		++realm->nc;

		if (realm->algorithm)
			err |= mbuf_printf(mb, ", algorithm=%s",
					   realm->algorithm);

		err |= mbuf_write_str(mb, "\r\n");
		if (err)
			break;
	}

	return err;
}


/**
 * Allocate a SIP authentication state
 *
 * @param authp Pointer to allocated SIP authentication state
 * @param authh Authentication handler
 * @param arg   Handler argument
 * @param ref   True to mem_ref() argument
 *
 * @return 0 if success, otherwise errorcode
 */
int sip_auth_alloc(struct sip_auth **authp, sip_auth_h *authh,
		   void *arg, bool ref)
{
	struct sip_auth *auth;

	if (!authp)
		return EINVAL;

	auth = mem_zalloc(sizeof(*auth), auth_destructor);
	if (!auth)
		return ENOMEM;

	auth->authh = authh ? authh : dummy_handler;
	auth->arg   = ref ? mem_ref(arg) : arg;
	auth->ref   = ref;

	*authp = auth;

	return 0;
}


/**
 * Reset a SIP authentication state
 *
 * @param auth SIP Authentication state
 */
void sip_auth_reset(struct sip_auth *auth)
{
	if (!auth)
		return;

	list_flush(&auth->realml);
}
