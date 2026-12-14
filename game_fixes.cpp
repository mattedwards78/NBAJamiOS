// NBA Jam: game-specific host code.
//
// Every address belongs to default.xex 0.0.0.2 (title 4541094C, media 72098D69),
// as pinned in disc-manifest.json.
//
// This port started from NCAA Football 14's (also EA, same era). Its hooks were for NCAA's own
// addresses and are not carried over. Fixes for NBA Jam go here as they are found, e.g. EA's
// semaphore wake order or the XDK GPU-wait spin, once their addresses in this executable are known.

#include "nbajam_pch.h"
