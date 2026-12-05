"""Embed project-authored docs/api-v1.md in native RP2040 firmware."""
from pathlib import Path
repo=Path(__file__).resolve().parents[1]
src=repo/"src/main.cpp"
md=(repo.parent/"docs/api-v1.md").read_text("utf-8")
assert ")apimd" not in md
s=src.read_text("utf-8")
a=s.index('static const char api_docs[] PROGMEM=R"apimd(')
b=s.index(')apimd";',a)+len(')apimd";')
s=s[:a]+'static const char api_docs[] PROGMEM=R"apimd('+md+')apimd";'+s[b:]
src.write_text(s,"utf-8")
print("Embedded API Markdown",len(md.encode("utf-8")),"UTF-8 bytes")
