// SPDX-License-Identifier: GPL-3.0-or-later
// A version of the app that never reports its start. A real program and not a script, because macOS finds the started
// version by the path of its program. It ends by itself after a minute, in case a test does not end it.
#include <chrono>
#include <thread>

int main()
{
    std::this_thread::sleep_for(std::chrono::minutes(1));
    return 0;
}
