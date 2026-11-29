#ifndef RP_POLICY_H
#define RP_POLICY_H
enum RPDecision { RP_WAIT, RP_SKIP, RP_REPOST, RP_ADD_NOTE };
static enum RPDecision rp_decide(int running, int at_limit, int matches,
    int attempted, int reposted, int can_repost, int wants_note, int has_note) {
    if (!running || at_limit) return RP_WAIT;
    if (!matches || attempted) return RP_SKIP;
    if (reposted) return wants_note && !has_note ? RP_ADD_NOTE : RP_SKIP;
    return can_repost ? RP_REPOST : RP_SKIP;
}
#endif
