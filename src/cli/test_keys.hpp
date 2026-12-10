#pragma once
#include "companion.hpp"
#include <string>
#include <vector>

namespace cli {
int test_key_code(const std::string &key);
std::string test_keyboard_event(const std::string &devices);
bool test_window_focused(const companion::Json &tree, int pid);
void send_test_keys(int pid, double hold, const std::vector<std::string> &keys);
} // namespace cli
