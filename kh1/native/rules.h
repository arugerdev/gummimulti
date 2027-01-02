// What the host decides for both. The guest follows it while they play together, and alone nothing changes.
#pragma once
#include "wire.h"

namespace rules {
struct Set { uint8_t names, trade, life, harm; };
static const float LIFE[] = {1, 1.5f, 2, 3}, HARM[] = {.5f, 1, 1.5f, 2};
static Set own = {1, 1, 0, 1}, theirs = {1, 1, 0, 1};
static bool on; // with a friend
inline Set &now() { return on && !wire::host ? theirs : own; }
inline float life() { return on ? LIFE[now().life & 3] : 1; }
inline float harm() { return on ? HARM[now().harm & 3] : 1; }
}
