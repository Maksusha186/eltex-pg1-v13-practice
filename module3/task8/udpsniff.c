#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <poll.h>
#include <time.h>
#include <stdint.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <net/if.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <netinet/udp.h>
#include <linux/if_packet.h>
#include <linux/if_ether.h>
#include <linux/sockios.h>

enum { F_CHAT = 1, F_DNS, F_PORT, F_ALL };

struct rec {
    double t;
    double abs;
    unsigned char smac[6], dmac[6];
    struct in_addr sip, dip;
    uint16_t sport, dport;
    uint16_t udplen, ipid;
    uint16_t frame_len;
    char payload[72];
    int pkttype;
};

static volatile sig_atomic_t stop_flag = 0;
static void on_signal(int s) { (void)s; stop_flag = 1; }

static int filter = 0, fport = 0, chat_port = 5000;

static int match(uint16_t sp, uint16_t dp)
{
    switch (filter) {
    case F_CHAT: return sp == chat_port || dp == chat_port;
    case F_DNS:  return sp == 53 || dp == 53;
    case F_PORT: return sp == fport || dp == fport;
    default:     return 1;
    }
}

static const char *fname(void)
{
    switch (filter) {
    case F_CHAT: return "чат (задание 6)";
    case F_DNS:  return "DNS (UDP/53)";
    case F_PORT: return "заданный UDP-порт";
    default:     return "все UDP";
    }
}

static void mac_str(const unsigned char *m, char *out)
{
    sprintf(out, "%02x:%02x:%02x:%02x:%02x:%02x", m[0], m[1], m[2], m[3], m[4], m[5]);
}

static void print_header(FILE *f)
{
    fprintf(f, "%-4s %-10s %-10s %-17s %-17s %-15s %-15s %-6s %-6s %-5s %s\n",
            "No", "t_start,s", "t_1st,s", "SRC MAC", "DST MAC", "SRC IP", "DST IP",
            "SPORT", "DPORT", "LEN", "UDP payload");
}

static void print_rec(FILE *f, int no, const struct rec *r, double first_abs)
{
    char sm[18], dm[18], si[16], di[16];
    mac_str(r->smac, sm); mac_str(r->dmac, dm);
    inet_ntop(AF_INET, &r->sip, si, sizeof si);
    inet_ntop(AF_INET, &r->dip, di, sizeof di);
    fprintf(f, "%-4d %-10.6f %-10.6f %-17s %-17s %-15s %-15s %-6u %-6u %-5u %s\n",
            no, r->t, r->abs - first_abs, sm, dm, si, di, r->sport, r->dport, (unsigned)(r->udplen - 8), r->payload);
}

int main(int argc, char **argv)
{
    const char *ifname = NULL, *outfile = NULL, *pcapfile = NULL;
    int duration = 30, maxn = 0;

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-f") && i + 1 < argc) {
            i++;
            filter = !strcmp(argv[i], "chat") ? F_CHAT : !strcmp(argv[i], "dns") ? F_DNS :
                     !strcmp(argv[i], "port") ? F_PORT : !strcmp(argv[i], "all") ? F_ALL : -1;
            if (filter < 0) { fprintf(stderr, "Неизвестный фильтр '%s'\n", argv[i]); return 2; }
        }
        else if (!strcmp(argv[i], "-P") && i + 1 < argc) fport = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-c") && i + 1 < argc) chat_port = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-i") && i + 1 < argc) ifname = argv[++i];
        else if (!strcmp(argv[i], "-t") && i + 1 < argc) duration = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-n") && i + 1 < argc) maxn = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-o") && i + 1 < argc) outfile = argv[++i];
        else if (!strcmp(argv[i], "-w") && i + 1 < argc) pcapfile = argv[++i];
        else { fprintf(stderr, "Использование: %s [-f chat|dns|port|all] [-P порт] [-c порт_чата] [-i iface] [-t сек] [-n N] [-o txt] [-w pcap]\n", argv[0]); return 2; }
    }
    if (!filter) {
        printf("Выберите фильтр:\n 1) сообщения чата (UDP порт %d)\n 2) DNS (UDP порт 53)\n 3) указанный UDP-порт\n 4) все UDP\n> ", chat_port);
        int c = 0;
        if (scanf("%d", &c) != 1 || c < 1 || c > 4) { fprintf(stderr, "Некорректный выбор\n"); return 2; }
        filter = c == 1 ? F_CHAT : c == 2 ? F_DNS : c == 3 ? F_PORT : F_ALL;
    }
    if (filter == F_PORT && fport == 0) {
        printf("Введите UDP-порт: ");
        if (scanf("%d", &fport) != 1) return 2;
    }
    if (filter == F_PORT && (fport < 1 || fport > 65535)) { fprintf(stderr, "Некорректный порт\n"); return 2; }
    if (duration < 1) duration = 1;

    int s = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_IP));
    if (s < 0) { fprintf(stderr, "socket(AF_PACKET): %s (нужны права root)\n", strerror(errno)); return 1; }
    if (ifname) {
        struct sockaddr_ll ll;
        memset(&ll, 0, sizeof ll);
        ll.sll_family = AF_PACKET;
        ll.sll_protocol = htons(ETH_P_IP);
        ll.sll_ifindex = (int)if_nametoindex(ifname);
        if (!ll.sll_ifindex) { fprintf(stderr, "Нет интерфейса %s\n", ifname); return 1; }
        if (bind(s, (struct sockaddr *)&ll, sizeof ll) < 0) { perror("bind"); return 1; }
    }

    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    FILE *pcap = NULL;
    if (pcapfile) {
        pcap = fopen(pcapfile, "wb");
        if (!pcap) { perror("pcap"); return 1; }
        uint32_t gh[6] = { 0xa1b2c3d4, 0x00040002, 0, 0, 65535, 1 };
        fwrite(gh, 1, 24, pcap);
    }

    size_t cap = 256, n = 0;
    struct rec *recs = malloc(cap * sizeof *recs);
    struct timespec t0, now;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    printf("Захват: фильтр = %s, интерфейс = %s, до %d сек%s. Ctrl+C - досрочно.\n", fname(), ifname ? ifname : "все", duration, maxn ? " или N пакетов" : "");
    fflush(stdout);

    unsigned char buf[65536];
    while (!stop_flag) {
        clock_gettime(CLOCK_MONOTONIC, &now);
        double el = (double)(now.tv_sec - t0.tv_sec) + (double)(now.tv_nsec - t0.tv_nsec) / 1e9;
        if (el >= duration) break;
        if (maxn && (int)n >= maxn) break;
        struct pollfd pf = { s, POLLIN, 0 };
        int pr = poll(&pf, 1, 100);
        if (pr < 0) { if (errno == EINTR) continue; perror("poll"); break; }
        if (pr == 0) continue;

        struct sockaddr_ll from;
        socklen_t fl = sizeof from;
        ssize_t len = recvfrom(s, buf, sizeof buf, 0, (struct sockaddr *)&from, &fl);
        if (len < (ssize_t)(sizeof(struct ethhdr) + sizeof(struct iphdr))) continue;

        struct timeval tv;
        if (ioctl(s, SIOCGSTAMP, &tv) < 0) gettimeofday(&tv, NULL);

        struct ethhdr *eh = (struct ethhdr *)buf;
        size_t off = sizeof *eh;
        uint16_t proto = ntohs(eh->h_proto);
        if (proto == 0x8100 && len >= (ssize_t)(off + 4)) { proto = ntohs(*(uint16_t *)(buf + off + 2)); off += 4; }
        if (proto != ETH_P_IP) continue;
        struct iphdr *ip = (struct iphdr *)(buf + off);
        if (ip->version != 4 || ip->protocol != IPPROTO_UDP) continue;
        size_t ihl = (size_t)ip->ihl * 4;
        if (ihl < 20 || (size_t)len < off + ihl + sizeof(struct udphdr)) continue;
        if (ntohs(ip->frag_off) & 0x1fff) continue;
        struct udphdr *u = (struct udphdr *)(buf + off + ihl);
        uint16_t sp = ntohs(u->source), dp = ntohs(u->dest);
        if (!match(sp, dp)) continue;

        if (pcap) {
            uint32_t ph[4] = { (uint32_t)tv.tv_sec, (uint32_t)tv.tv_usec, (uint32_t)len, (uint32_t)len };
            fwrite(ph, 1, 16, pcap);
            fwrite(buf, 1, (size_t)len, pcap);
        }

        if (n == cap) { cap *= 2; recs = realloc(recs, cap * sizeof *recs); }
        struct rec *r = &recs[n++];
        memset(r, 0, sizeof *r);
        clock_gettime(CLOCK_MONOTONIC, &now);
        r->abs = (double)tv.tv_sec + (double)tv.tv_usec / 1e6;
        r->t = (double)(now.tv_sec - t0.tv_sec) + (double)(now.tv_nsec - t0.tv_nsec) / 1e9;
        memcpy(r->smac, eh->h_source, 6);
        memcpy(r->dmac, eh->h_dest, 6);
        r->sip.s_addr = ip->saddr;
        r->dip.s_addr = ip->daddr;
        r->sport = sp; r->dport = dp;
        r->udplen = ntohs(u->len);
        r->ipid = ntohs(ip->id);
        r->frame_len = (uint16_t)len;
        r->pkttype = from.sll_pkttype;
        size_t poff = off + ihl + 8;
        size_t plen = (size_t)len > poff ? (size_t)len - poff : 0;
        if (plen > r->udplen - 8u) plen = r->udplen >= 8 ? r->udplen - 8u : 0;
        size_t shown = plen < sizeof r->payload - 1 ? plen : sizeof r->payload - 1;
        for (size_t i = 0; i < shown; i++) {
            unsigned char ch = buf[poff + i];
            r->payload[i] = (ch >= 32 && ch < 127) ? (char)ch : '.';
        }
        printf("  захвачен пакет #%zu: %s:%u -> ", n, inet_ntoa(r->sip), sp);
        printf("%s:%u\n", inet_ntoa(r->dip), dp);
        fflush(stdout);
    }
    close(s);
    if (pcap) fclose(pcap);

    FILE *out = outfile ? fopen(outfile, "w") : NULL;
    FILE *dst[2] = { stdout, out };
    for (int k = 0; k < 2; k++) {
        if (!dst[k]) continue;
        fprintf(dst[k], "\n=== Результат захвата: фильтр = %s, пакетов: %zu ===\n"
                        "t_start,s - время с начала захвата; t_1st,s - время от первого пакета (как колонка Time в Wireshark)\n", fname(), n);
        print_header(dst[k]);
        for (size_t i = 0; i < n; i++) print_rec(dst[k], (int)i + 1, &recs[i], recs[0].abs);
    }
    if (out) { fclose(out); printf("Результат сохранен в %s\n", outfile); }
    if (pcap) printf("Кадры сохранены в %s (открыть в Wireshark)\n", pcapfile);
    free(recs);
    return 0;
}
