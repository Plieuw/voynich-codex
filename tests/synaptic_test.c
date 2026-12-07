/* SPDX-License-Identifier: GPL-3.0-only */
/* Host test of SYNAPTIC's router (firmware/src/synaptic.c): many nodes in one process, links as queues, a shared
 * clock. Checks the work document's hard rule (every node reaches every other, also through relays), duplicates and
 * loops, TTL, a node dropping out, failover, and malformed frames. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../firmware/src/synaptic.c"

#define NN 10
#define QN 4096
static sn_node_t node[NN];
static int adj[NN][NN];                          /* link index of j at i, -1: none */
static int peer_of[NN][SN_LINKS];                /* the node at the other end of i's link l */
static uint32_t now;
static struct { int to, link; uint8_t b[SN_FRAME_MAX]; uint32_t n; } q[QN];
static uint32_t qw, qr, frames;
static int got[NN][SN_NTYPES];                   /* events delivered per node and type */
static uint16_t lost_id[NN][16];
static int nlost[NN];

static int tx(void *ctx, uint32_t link, const uint8_t *b, uint32_t n)
{
    int i = (int)(intptr_t)ctx, j = peer_of[i][link];
    if (j < 0 || qw - qr >= QN)
        return -1;
    q[qw % QN].to = j;
    q[qw % QN].link = adj[j][i];
    memcpy(q[qw % QN].b, b, n);
    q[qw % QN].n = n;
    qw++;
    frames++;
    return 0;
}
static void deliver(void *ctx, const sn_frame_t *f, uint32_t peer) { (void)peer; got[(intptr_t)ctx][f->type]++; }
static void lost(void *ctx, uint16_t id) { int i = (int)(intptr_t)ctx; if (nlost[i] < 16) lost_id[i][nlost[i]++] = id; }

static void pump(void)
{
    while (qr != qw) {
        int to = q[qr % QN].to, l = q[qr % QN].link;
        uint8_t b[SN_FRAME_MAX];
        uint32_t n = q[qr % QN].n;
        memcpy(b, q[qr % QN].b, n);
        qr++;
        if (l >= 0 && node[to].link_up[l])
            sn_rx(&node[to], (uint32_t)l, b, n, now);
    }
}
static void setup(int n)
{
    int i, j;
    memset(adj, -1, sizeof adj);
    memset(peer_of, -1, sizeof peer_of);
    memset(got, 0, sizeof got);
    memset(nlost, 0, sizeof nlost);
    qr = qw = frames = 0;
    now = 1000;
    for (i = 0; i < n; i++) {
        sn_init(&node[i], (uint16_t)(100 + i * 37), SN_LINKS);
        node[i].ctx = (void *)(intptr_t)i;
        node[i].send = tx;
        node[i].deliver = deliver;
        node[i].lost = lost;
        node[i].hello_ms = now - (uint32_t)(i * 50);   /* (not all in step) */
    }
    (void)j;
}
static void connect(int a, int b)
{
    int la = 0, lb = 0;
    while (peer_of[a][la] >= 0) la++;
    while (peer_of[b][lb] >= 0) lb++;
    peer_of[a][la] = b; adj[a][b] = la; node[a].link_up[la] = 1;
    peer_of[b][lb] = a; adj[b][a] = lb; node[b].link_up[lb] = 1;
}
static void cut(int a, int b)
{
    node[a].link_up[adj[a][b]] = 0;
    node[b].link_up[adj[b][a]] = 0;
}
static void run(uint32_t ms, int n)
{
    uint32_t t;
    int i;
    for (t = 0; t < ms; t += 10) {
        now += 10;
        for (i = 0; i < n; i++)
            sn_tick(&node[i], now);
        pump();
    }
}

static int bad;
static void check(const char *what, int ok) { printf("%-66s %s\n", what, ok ? "ok" : "FAIL"); bad += !ok; }

int main(void)
{
    int i, k;
    uint8_t p[2] = {60, 100};

    setup(4);                                    /* A - B - C - D */
    connect(0, 1); connect(1, 2); connect(2, 3);
    run(2500, 4);
    k = sn_peer_find(&node[0], node[3].id);
    check("chain A-B-C-D: A knows D, 3 hops away, through its one link", k >= 0 && node[0].peer[k].hops == 3);
    check("every node knows the other three", sn_peers(&node[0]) == 3 && sn_peers(&node[1]) == 3 &&
          sn_peers(&node[2]) == 3 && sn_peers(&node[3]) == 3);
    memset(got, 0, sizeof got);
    sn_send(&node[0], SN_NOTE_ON, node[3].id, p, 2, now);
    pump();
    check("A -> D (unicast): D gets it once, B and C only relay", got[3][SN_NOTE_ON] == 1 && !got[1][SN_NOTE_ON] &&
          !got[2][SN_NOTE_ON]);
    memset(got, 0, sizeof got);
    sn_send(&node[3], SN_NOTE_ON, node[0].id, p, 2, now);
    pump();
    check("D -> A: the other way", got[0][SN_NOTE_ON] == 1);
    memset(got, 0, sizeof got);
    sn_send(&node[1], SN_NOTE_ON, SN_BROADCAST, p, 2, now);
    pump();
    check("B to everyone: A, C, D once each, B not itself", got[0][SN_NOTE_ON] == 1 && got[2][SN_NOTE_ON] == 1 &&
          got[3][SN_NOTE_ON] == 1 && !got[1][SN_NOTE_ON]);

    setup(4);                                    /* a ring: A - B - C - D - A */
    connect(0, 1); connect(1, 2); connect(2, 3); connect(3, 0);
    run(2500, 4);
    memset(got, 0, sizeof got);
    frames = 0;
    sn_send(&node[0], SN_NOTE_ON, SN_BROADCAST, p, 2, now);
    pump();
    check("ring: a broadcast reaches each node once, no loop", got[1][SN_NOTE_ON] == 1 && got[2][SN_NOTE_ON] == 1 &&
          got[3][SN_NOTE_ON] == 1 && !got[0][SN_NOTE_ON]);
    check("ring: the frames sent stay bounded (<= 2 per link)", frames <= 8u);
    {
        uint32_t d = node[0].dup + node[1].dup + node[2].dup + node[3].dup;
        check("ring: the copies that came round were dropped as duplicates", d > 0u);
    }

    setup(9);                                    /* TTL: a chain of 9 */
    for (i = 0; i < 8; i++)
        connect(i, i + 1);
    run(2500, 9);
    memset(got, 0, sizeof got);
    sn_send(&node[0], SN_NOTE_ON, SN_BROADCAST, p, 2, now);
    pump();
    check("chain of 9: TTL 6 reaches six nodes, not the 7th and 8th", got[6][SN_NOTE_ON] == 1 && !got[7][SN_NOTE_ON] &&
          !got[8][SN_NOTE_ON]);

    setup(4);                                    /* a node drops out: A - B - C - D, C goes */
    connect(0, 1); connect(1, 2); connect(2, 3);
    run(2500, 4);
    cut(1, 2);
    cut(2, 3);
    run(5000, 4);
    check("C gone: A forgets C and D (its notes can be released)", nlost[0] == 2 && sn_peer_find(&node[0], node[2].id) < 0 &&
          sn_peer_find(&node[0], node[3].id) < 0);
    check("... and keeps B; A and B still play together", sn_peer_find(&node[0], node[1].id) >= 0 &&
          (memset(got, 0, sizeof got), sn_send(&node[0], SN_NOTE_ON, node[1].id, p, 2, now), pump(), got[1][SN_NOTE_ON] == 1));

    setup(4);                                    /* failover: A-B-D and A-C-D; B goes */
    connect(0, 1); connect(1, 3); connect(0, 2); connect(2, 3);
    run(2500, 4);
    cut(0, 1);
    cut(1, 3);
    memset(got, 0, sizeof got);
    sn_send(&node[0], SN_NOTE_ON, node[3].id, p, 2, now);
    pump();
    check("failover: B gone, A -> D arrives over C at once", got[3][SN_NOTE_ON] == 1);

    setup(2);                                    /* DUET, and malformed frames */
    connect(0, 1);
    run(1500, 2);
    check("DUET: two nodes find each other", sn_peers(&node[0]) == 1 && sn_peers(&node[1]) == 1);
    {
        uint8_t junk[20] = {0xF0, 0x7D, 0x4C, 0x4D, 0x01, 99, 6, 0, 0, 1, 0, 2, 0, 3, 0, 0xF7};
        uint8_t hi[16] = {0xF0, 0x7D, 0x4C, 0x4D, 0x01, SN_NOTE_ON, 6, 0, 0x80, 1, 0, 2, 0, 3, 0, 0xF7};
        uint32_t b0 = node[1].bad;
        sn_rx(&node[1], 0, junk, 16, now);
        sn_rx(&node[1], 0, hi, 16, now);
        sn_rx(&node[1], 0, junk, 5, now);
        check("an unknown type, a byte over 7 bits, a short frame: refused", node[1].bad == b0 + 3u);
    }
    {
        sn_frame_t f = {SN_LEVELS, 6, 0, 3, 0x1234, SN_BROADCAST, 0x2ABC, {1, 2, 127}}, g;
        uint8_t b[SN_FRAME_MAX];
        uint32_t n = sn_encode(&f, b);
        check("encode / decode round trip (14-bit fields, payload)", sn_decode(b, n, &g) == 0 && g.src == 0x1234 &&
              g.dst == SN_BROADCAST && g.eid == 0x2ABC && g.len == 3 && g.p[2] == 127 && n == 19u);
    }
    printf(bad ? "%d FAILED\n" : "all ok\n", bad);
    return bad != 0;
}
