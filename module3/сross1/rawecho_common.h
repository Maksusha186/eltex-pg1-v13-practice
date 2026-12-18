#ifndef RAWECHO_COMMON_H
#define RAWECHO_COMMON_H
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <netinet/udp.h>
#include <arpa/inet.h>

#define CLOSE_MSG "__CLOSE__"
#define MAX_PAYLOAD 1400

static inline int raw_udp_send(int s, struct in_addr dst, uint16_t sport, uint16_t dport, const void *data, size_t len)
{
    unsigned char pkt[sizeof(struct udphdr) + MAX_PAYLOAD];
    if (len > MAX_PAYLOAD) { errno = EMSGSIZE; return -1; }
    struct udphdr *u = (struct udphdr *)pkt;
    u->source = htons(sport);
    u->dest = htons(dport);
    u->len = htons((uint16_t)(sizeof *u + len));
    u->check = 0;
    memcpy(pkt + sizeof *u, data, len);
    struct sockaddr_in to;
    memset(&to, 0, sizeof to);
    to.sin_family = AF_INET;
    to.sin_addr = dst;
    return (int)sendto(s, pkt, sizeof *u + len, 0, (struct sockaddr *)&to, sizeof to);
}

static inline int raw_udp_parse(const unsigned char *buf, size_t n, struct in_addr *src, uint16_t *sport,
                                uint16_t *dport, const unsigned char **payload, size_t *plen)
{
    if (n < sizeof(struct iphdr)) return -1;
    const struct iphdr *ip = (const struct iphdr *)buf;
    size_t ihl = (size_t)ip->ihl * 4;
    if (ip->protocol != IPPROTO_UDP || ihl < 20 || n < ihl + sizeof(struct udphdr)) return -1;
    const struct udphdr *u = (const struct udphdr *)(buf + ihl);
    size_t ulen = ntohs(u->len);
    if (ulen < sizeof *u || ihl + ulen > n) return -1;
    src->s_addr = ip->saddr;
    *sport = ntohs(u->source);
    *dport = ntohs(u->dest);
    *payload = buf + ihl + sizeof *u;
    *plen = ulen - sizeof *u;
    return 0;
}
#endif
