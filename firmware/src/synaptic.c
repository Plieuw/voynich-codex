/* SPDX-License-Identifier: GPL-3.0-only */
/* LIMINAL: SYNAPTIC, the router (LIMINAL_WORKDOCUMENT_v2.0.md §4, §6). Pure C: no hardware, no MIDI ring; the
 * firmware (synnet.c) gives it links and a clock, the host test (tests/synaptic_test.c) runs many nodes in one process.
 *
 * Every node has an identity (14 bits, random, kept in flash) and talks in events:
 *
 *   F0 7D 4C 4D 01  type ttl hops  src(2) dst(2) eid(2)  len  payload(len)  F7        (all 7-bit; 2 bytes = 14 bits)
 *   7D: the non-commercial SysEx ID; 4C 4D: "LM". dst 3FFF: everyone. eid: the source's own event counter.
 *
 * Logical full mesh (§4) without a radio link to every node: every node is source, destination and relay. A frame not
 * for this node alone goes on over every other link (or, unicast, over the link its destination was last heard on);
 * each node keeps the (source, event ID) pairs it saw for a few seconds and never handles or forwards one twice
 * (§6.1: duplicates, loops), and TTL bounds the hops. So A reaches D in A - B - C - D, a ring does not echo, and a node
 * dropping out stops nothing else: its peers just stop hearing its HELLOs and forget it (the caller releases its
 * notes). Routes are relearnt from every frame, so a relay that goes away is routed around by flooding until heard.
 *
 * Relay carries a frame unchanged (§4.1 rule 8): only ttl and hops change. No node has authority over another
 * (rule 4): HELLO is everyone's beacon, nothing more. */

#define SN_LINKS 4u                  /* physical links per node (today: BLE, one link; the router takes more) */
#define SN_PEERS 8u                  /* nodes known at a time */
#define SN_DEDUP 48u                 /* (source, event) pairs remembered */
#define SN_PAYLOAD 16u
#define SN_TTL 6u                    /* hops a frame may take (a group of 7 in a chain) */
#define SN_HELLO_MS 1000u
#define SN_PEER_MS 3500u             /* a peer not heard for this long is gone */
#define SN_DEDUP_MS 5000u
#define SN_BROADCAST 0x3FFFu
#define SN_FRAME_MAX (2u + 14u + SN_PAYLOAD)

enum { SN_HELLO = 1, SN_NOTE_ON, SN_NOTE_OFF, SN_ALL_OFF, SN_LEVELS, SN_GRAFT, SN_BEAT, SN_NTYPES };

typedef struct {
    uint8_t type, ttl, hops, len;
    uint16_t src, dst, eid;
    uint8_t p[SN_PAYLOAD];
} sn_frame_t;

typedef struct {
    uint16_t id;
    uint8_t live, link, hops;
    uint32_t seen_ms;
    uint8_t caps[SN_PAYLOAD], ncaps;   /* its last HELLO's payload: what it offers (the caller's format) */
} sn_peer_t;

typedef struct sn_node sn_node_t;
struct sn_node {
    uint16_t id, eid;
    uint8_t nlinks;
    uint8_t link_up[SN_LINKS];
    void *ctx;
    int (*send)(void *ctx, uint32_t link, const uint8_t *b, uint32_t n);     /* a frame out on a link: 0 sent */
    void (*deliver)(void *ctx, const sn_frame_t *f, uint32_t peer);          /* an event for this node */
    void (*lost)(void *ctx, uint16_t id);                                     /* a peer gone */
    sn_peer_t peer[SN_PEERS];
    struct { uint16_t src, eid; uint32_t ms; } seen[SN_DEDUP];
    uint32_t seen_w;
    uint32_t hello_ms;
    uint8_t hello[SN_PAYLOAD], nhello;
    uint32_t rx, fwd, dup, sent, bad, drop;   /* counters (the screen, the tests) */
};

static uint32_t sn_encode(const sn_frame_t *f, uint8_t *b)
{
    uint32_t i, n = 0;
    b[n++] = 0xF0; b[n++] = 0x7D; b[n++] = 0x4C; b[n++] = 0x4D; b[n++] = 0x01;
    b[n++] = f->type & 127u; b[n++] = f->ttl & 127u; b[n++] = f->hops & 127u;
    b[n++] = (uint8_t)(f->src >> 7 & 127u); b[n++] = (uint8_t)(f->src & 127u);
    b[n++] = (uint8_t)(f->dst >> 7 & 127u); b[n++] = (uint8_t)(f->dst & 127u);
    b[n++] = (uint8_t)(f->eid >> 7 & 127u); b[n++] = (uint8_t)(f->eid & 127u);
    b[n++] = f->len;
    for (i = 0; i < f->len && i < SN_PAYLOAD; i++)
        b[n++] = f->p[i] & 127u;
    b[n++] = 0xF7;
    return n;
}

static int sn_decode(const uint8_t *b, uint32_t n, sn_frame_t *f)   /* 0 ok */
{
    uint32_t i;
    if (n < 16u || b[0] != 0xF0 || b[1] != 0x7D || b[2] != 0x4C || b[3] != 0x4D || b[4] != 0x01 || b[n - 1u] != 0xF7)
        return -1;
    for (i = 1; i + 1u < n; i++)
        if (b[i] & 0x80u)
            return -1;
    f->type = b[5]; f->ttl = b[6]; f->hops = b[7];
    f->src = (uint16_t)(b[8] << 7 | b[9]);
    f->dst = (uint16_t)(b[10] << 7 | b[11]);
    f->eid = (uint16_t)(b[12] << 7 | b[13]);
    f->len = b[14];
    if (f->len > SN_PAYLOAD || n != 16u + f->len || !f->type || f->type >= SN_NTYPES)
        return -1;
    for (i = 0; i < f->len; i++)
        f->p[i] = b[15u + i];
    return 0;
}

static void sn_init(sn_node_t *s, uint16_t id, uint32_t nlinks)
{
    uint32_t i;
    for (i = 0; i < sizeof *s; i++)
        ((uint8_t *)s)[i] = 0;
    s->id = (uint16_t)(id & 0x3FFFu);
    if (s->id == 0u || s->id == SN_BROADCAST)
        s->id = 1u;
    s->nlinks = (uint8_t)(nlinks < SN_LINKS ? nlinks : SN_LINKS);
}

static int sn_seen(sn_node_t *s, uint16_t src, uint16_t eid, uint32_t now)   /* 1: seen before; else remember it */
{
    uint32_t i;
    for (i = 0; i < SN_DEDUP; i++)
        if (s->seen[i].ms && s->seen[i].src == src && s->seen[i].eid == eid && now - s->seen[i].ms < SN_DEDUP_MS)
            return 1;
    i = s->seen_w++ % SN_DEDUP;
    s->seen[i].src = src;
    s->seen[i].eid = eid;
    s->seen[i].ms = now ? now : 1u;              /* (0: an empty slot) */
    return 0;
}

static int sn_peer_find(const sn_node_t *s, uint16_t id)
{
    uint32_t i;
    for (i = 0; i < SN_PEERS; i++)
        if (s->peer[i].live && s->peer[i].id == id)
            return (int)i;
    return -1;
}

static int sn_peer_learn(sn_node_t *s, uint16_t id, uint32_t link, uint32_t hops, uint32_t now)
{
    int k = sn_peer_find(s, id);
    uint32_t i, old = 0;
    if (k < 0) {
        for (i = 0; i < SN_PEERS; i++)
            if (!s->peer[i].live) {
                k = (int)i;
                break;
            }
        if (k < 0)                                   /* full: the one not heard longest */
            for (i = 0; i < SN_PEERS; i++)
                if (now - s->peer[i].seen_ms >= old) {
                    old = now - s->peer[i].seen_ms;
                    k = (int)i;
                }
        s->peer[k].id = id;
        s->peer[k].live = 1;
        s->peer[k].ncaps = 0;
        s->peer[k].hops = 0xFF;
    }
    /* the route: the link it came in on; a shorter way wins, a stale one is replaced */
    if (hops <= s->peer[k].hops || now - s->peer[k].seen_ms > SN_HELLO_MS + 500u || s->peer[k].link == link) {
        s->peer[k].link = (uint8_t)link;
        s->peer[k].hops = (uint8_t)hops;
    }
    s->peer[k].seen_ms = now;
    return k;
}

static void sn_out(sn_node_t *s, const sn_frame_t *f, int except)   /* over every live link but one */
{
    uint8_t b[SN_FRAME_MAX];
    uint32_t n = sn_encode(f, b), l;
    for (l = 0; l < s->nlinks; l++)
        if ((int)l != except && s->link_up[l]) {
            if (s->send(s->ctx, l, b, n) == 0)
                s->sent++;
            else
                s->drop++;
        }
}

static void sn_route(sn_node_t *s, const sn_frame_t *f, int from)
{
    int k = f->dst == SN_BROADCAST ? -1 : sn_peer_find(s, f->dst);
    if (k >= 0 && s->link_up[s->peer[k].link] && (int)s->peer[k].link != from) {
        uint8_t b[SN_FRAME_MAX];
        uint32_t n = sn_encode(f, b);
        if (s->send(s->ctx, s->peer[k].link, b, n) == 0)
            s->sent++;
        else
            s->drop++;
    } else
        sn_out(s, f, from);
}

/* an event from this node: dst a node or SN_BROADCAST; 0 sent */
static int sn_send(sn_node_t *s, uint32_t type, uint16_t dst, const uint8_t *p, uint32_t len, uint32_t now)
{
    sn_frame_t f;
    uint32_t i;
    if (len > SN_PAYLOAD)
        return -1;
    f.type = (uint8_t)type;
    f.ttl = SN_TTL;
    f.hops = 0;
    f.src = s->id;
    f.dst = dst;
    f.eid = s->eid = (uint16_t)((s->eid + 1u) & 0x3FFFu);
    f.len = (uint8_t)len;
    for (i = 0; i < len; i++)
        f.p[i] = p[i] & 127u;
    (void)sn_seen(s, f.src, f.eid, now);         /* (its own, coming back round a loop: dropped) */
    sn_route(s, &f, -1);
    return 0;
}

/* a frame in from a link */
static void sn_rx(sn_node_t *s, uint32_t link, const uint8_t *b, uint32_t n, uint32_t now)
{
    sn_frame_t f;
    int k;
    if (sn_decode(b, n, &f) != 0) {
        s->bad++;
        return;
    }
    if (f.src == s->id || sn_seen(s, f.src, f.eid, now)) {
        s->dup++;
        return;
    }
    s->rx++;
    k = sn_peer_learn(s, f.src, link, f.hops + 1u, now);
    if (f.type == SN_HELLO) {
        uint32_t i;
        for (i = 0; i < f.len; i++)
            s->peer[k].caps[i] = f.p[i];
        s->peer[k].ncaps = f.len;
    }
    if (f.dst == s->id || f.dst == SN_BROADCAST)
        s->deliver(s->ctx, &f, (uint32_t)k);
    if (f.dst != s->id && f.ttl > 1u) {           /* relay, unchanged but for ttl and hops */
        f.ttl--;
        f.hops++;
        s->fwd++;
        sn_route(s, &f, (int)link);
    }
}

/* once in a while (main loop): HELLO, and peers not heard from forgotten */
static void sn_tick(sn_node_t *s, uint32_t now)
{
    uint32_t i;
    if (now - s->hello_ms >= SN_HELLO_MS) {
        s->hello_ms = now;
        (void)sn_send(s, SN_HELLO, SN_BROADCAST, s->hello, s->nhello, now);
    }
    for (i = 0; i < SN_PEERS; i++)
        if (s->peer[i].live && now - s->peer[i].seen_ms > SN_PEER_MS) {
            s->peer[i].live = 0;
            if (s->lost)
                s->lost(s->ctx, s->peer[i].id);
        }
}

static uint32_t sn_peers(const sn_node_t *s)
{
    uint32_t i, n = 0;
    for (i = 0; i < SN_PEERS; i++)
        n += s->peer[i].live;
    return n;
}
