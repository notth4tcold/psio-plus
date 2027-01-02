#include <string.h>
#include "md5.h"

static const uint32_t K[64] = {
	0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
	0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
	0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
	0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
	0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
	0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
	0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
	0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391,
};
static const uint8_t R[4][4] = { { 7, 12, 17, 22 }, { 5, 9, 14, 20 }, { 4, 11, 16, 23 }, { 6, 10, 15, 21 } };

static void _bloco(Md5 *m, const uint8_t *p) {
	uint32_t a = m->h[0], b = m->h[1], c = m->h[2], d = m->h[3], w[16];
	memcpy(w, p, 64);
	for (int i = 0; i < 64; i++) {
		uint32_t f, t;
		int g;
		if (i < 16)      f = d ^ (b & (c ^ d)), g = i;
		else if (i < 32) f = c ^ (d & (b ^ c)), g = (5 * i + 1) & 15;
		else if (i < 48) f = b ^ c ^ d,         g = (3 * i + 5) & 15;
		else             f = c ^ (b | ~d),      g = (7 * i) & 15;
		f += a + K[i] + w[g];
		t = R[i >> 4][i & 3];
		a = d;
		d = c;
		c = b;
		b += f << t | f >> (32 - t);
	}
	m->h[0] += a;
	m->h[1] += b;
	m->h[2] += c;
	m->h[3] += d;
}

void md5_iniciar(Md5 *m) {
	static const uint32_t h[4] = { 0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476 };
	memcpy(m->h, h, 16);
	m->total = 0;
}

void md5_somar(Md5 *m, const void *dados, uint32_t n) {
	const uint8_t *p = dados;
	uint32_t tem = m->total & 63;
	m->total += n;
	if (tem) {
		uint32_t k = 64 - tem < n ? 64 - tem : n;
		memcpy(m->resto + tem, p, k);
		p += k;
		n -= k;
		if (tem + k < 64)
			return;
		_bloco(m, m->resto);
	}
	for (; n >= 64; p += 64, n -= 64)
		_bloco(m, p);
	memcpy(m->resto, p, n);
}

void md5_fechar(Md5 *m, uint8_t saida[16]) {
	static const uint8_t fim[64] = { 0x80 };
	uint32_t bits[2] = { m->total << 3, m->total >> 29 };
	md5_somar(m, fim, ((119 - (m->total & 63)) & 63) + 1);
	md5_somar(m, bits, 8);
	memcpy(saida, m->h, 16);
}
