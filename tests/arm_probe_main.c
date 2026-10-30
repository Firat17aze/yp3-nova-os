/* Minimal ARM target that links the real shuffle module; used to prove the toolchain and analysis path. */
#include "../src/core/nova_shuffle.h"

static nova_track_t order[64];

int main(void) {
	nova_shuffle_t s;
	nova_shuffle_init(&s, order, 64, 1234);
	nova_shuffle_next(&s);
	nova_shuffle_next(&s);
	return nova_shuffle_prev(&s);
}
