// Luck Miner settings. Change what you need, then put the program on the board again.
#pragma once

// The pool that hands out the work. It has to be a "solo" pool: one that pays the whole block
// to the address of whoever finds it. You can also change it over USB with: pool host port
#define POOL_HOST "public-pool.io"
#define POOL_PORT 21496

// A name for this board at the pool, so you can tell two boards apart. Letters and digits only.
#define WORKER_NAME "luck"

// How hard a "share" the board asks for. A share pays nothing: it only shows the pool, and you, that the
// board works. The pool decides. The two pools we tried in December 2026 both answered with 1, and at
// that level a board finds a share about once a day. Do not go below 0.0001.
#define ASK_DIFFICULTY 0.0002

// 1 uses both halves of the chip. 0 uses one, which runs a little cooler and half as fast.
#define HASH_ON_BOTH_CORES 1

// The small light on the board. It is GPIO 2 on most ESP32 DevKit boards.
#define PIN_LED 2
