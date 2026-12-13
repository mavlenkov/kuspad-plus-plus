"""Extract the exact upstream CONTEXTMENU_XML_CONTENT bytes for the Qt preview."""
import re
import sys
from pathlib import Path

source = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[1] / "PowerEditor/src/MISC/Common/NppConstants.h"
text = source.read_text(encoding="utf-8")
match = re.search(r'CONTEXTMENU_XML_CONTENT\[\] = "\\\r?\n(.*?)";', text, re.S)
if not match:
    raise SystemExit("CONTEXTMENU_XML_CONTENT not found")
body = match.group(1)
# The upstream literal is one C string continued with backslash-newline. Join those
# physical lines first, then decode the C escapes that the compiler would decode.
body = re.sub(r'\\\r?\n', '', body)
data = body.encode('ascii').decode('unicode_escape').encode('latin1')
if not data.startswith(b'<?xml version="1.0" encoding="UTF-8" ?>\r\n') or b'<ScintillaContextMenu>' not in data:
    raise SystemExit("unexpected context menu template extraction")
print('inline constexpr unsigned char nppContextMenuTemplateBytes[] = {')
for offset in range(0, len(data), 16):
    print('\t' + ','.join(str(byte) for byte in data[offset:offset + 16]) + ',')
print('};')
print(f'inline constexpr int nppContextMenuTemplateSize = {len(data)};')
