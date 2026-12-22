// Cửa sổ kiểm tra chính tả.
#pragma once
#include <windows.h>

#include <functional>

#include "spelling.h"

void showSpellWindow(HINSTANCE instance, const vk::Speller& speller, std::function<void()> editWords);
