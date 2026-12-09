/* tls: 已剥离本地 TLS 握手与证书加载，所有请求均通过中转服务器明文 HTTP 进行 */
#include "tls.h"

bool tls_ready(void) { return false; }
int tls_init(void) { return -1; }
void tls_exit(void) {}

int tls_get(const char *host, const char *path, const char *cookie_hdr,
            int *status, char *setcookies, size_t sc_n,
            char *body, size_t body_n) {
	(void)host; (void)path; (void)cookie_hdr;
	if (status) *status = 0;
	if (setcookies && sc_n) setcookies[0] = 0;
	if (body && body_n) body[0] = 0;
	return -1;
}
