#!/bin/sh
# The tests that don't need the game or Windows (g++ or clang++ with C++23).
set -e
cd "$(dirname "$0")/.."
c++ -std=c++23 -Wall -Wextra -O1 -o /tmp/wc_cards_test tests/cards_test.cpp src/Cards.cpp && /tmp/wc_cards_test
python3 tools/make_lang.py --check
python3 tests/check_esp.py
