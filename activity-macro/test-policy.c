#include <assert.h>
#include <stdio.h>
#include "RPPolicy.h"
int main(void) {
    // Exhaustive decision invariants over all input combinations.
    for (int bits=0; bits<256; bits++) {
        int r=bits&1,l=bits&2,m=bits&4,a=bits&8,p=bits&16,c=bits&32,w=bits&64,n=bits&128;
        enum RPDecision d=rp_decide(r,l,m,a,p,c,w,n);
        if (!r||l) assert(d==RP_WAIT);
        if (!m||a) assert(d!=RP_REPOST && d!=RP_ADD_NOTE);
        if (p) assert(d!=RP_REPOST);
        if (n && p) assert(d!=RP_ADD_NOTE);
        if (d==RP_ADD_NOTE) assert(r&&!l&&m&&!a&&p&&w&&!n);
        if (d==RP_REPOST) assert(r&&!l&&m&&!a&&!p&&c);
    }
    assert(rp_decide(1,0,1,0,0,1,1,0)==RP_REPOST);
    assert(rp_decide(1,0,1,0,1,0,1,0)==RP_ADD_NOTE);
    assert(rp_decide(1,0,1,0,1,1,1,1)==RP_SKIP);
    assert(rp_decide(1,0,1,1,0,1,1,0)==RP_SKIP);
    puts("PASS: all 256 submission policy combinations; existing notes, duplicates, limits and Stop.");
    return 0;
}
