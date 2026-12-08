from pathlib import Path
src=Path("src/main.cpp").read_text("utf-8")
start=src.index('<script>',src.index('R"html('))+len('<script>')
end=src.index('</script>',start)
target=Path(".pio/build/ota_lab/firmware_web_test.js")
target.write_text(src[start:end],"utf-8")
assert src.count('id="firmware-card"')==1
assert src.count('id="fw-upload"')==1
assert src.count("fwSetInstalled")==2
assert "EM-HA-FU-1.3.11-ota" in src
assert "FW_MAX_BYTES" in src
assert "X-OTA-Board" in src
assert "api.github.com/repos" in src
print("WEB_FIRMWARE_UI_STATIC_PASS",len(src[start:end]))
