#!/usr/bin/env python3
"""Embed web/index.html verbatim UTF-8 bytes into the RP2040 firmware raw string.
Run before PlatformIO build when changing the browser UI; do not edit the
generated C++ webpage literal independently.
"""
from pathlib import Path
repo=Path(__file__).resolve().parents[1]
src=repo/"src/main.cpp"
web=repo/"web/index.html"
s=src.read_text(encoding="utf-8")
html=web.read_text(encoding="utf-8")
assert ')html"' not in html, "HTML collides with C++ raw-string delimiter"
a=s.index('static const char webpage[] PROGMEM=R"html(')
b=s.index(')html";',a)+len(')html";')
s=s[:a]+'static const char webpage[] PROGMEM=R"html('+html+')html";'+s[b:]
src.write_text(s,encoding="utf-8")
print("Embedded",len(html.encode("utf-8")),"UTF-8 bytes")
