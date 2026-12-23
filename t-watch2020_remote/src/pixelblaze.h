#pragma once

#include <IPAddress.h>

// Send Next or Restart once and return whether the playlist state confirms it.
bool changePattern(const IPAddress &host, bool restart);
