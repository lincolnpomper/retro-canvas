#pragma once
#include "companion.hpp"

// Read-only compatibility for profiles created before runtime metadata existed.
void normalize_legacy_profile(companion::Json &profile);
