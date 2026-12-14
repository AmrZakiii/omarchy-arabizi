"""Turn the published demo's character vocabulary into fixed lookup tables."""

import json
import sys
from pathlib import Path


def compile_table(source, destination):
    vocab = json.loads(source.read_text())
    chars = vocab["chars"]
    if (vocab["pad"], vocab["unk"], vocab["eos"]) != (0, 1, 3) or len(chars) != 4978:
        raise ValueError("Unexpected character vocabulary")
    ids = {char: index + 4 for index, char in enumerate(chars)}
    # Only ASCII Arabizi is accepted as input. The output vocabulary is Unicode.
    tokens = ",".join(str(ids.get(chr(i), 1)) for i in range(128))
    letters = ",".join(str(ord(c)) for c in chars)
    destination.write_text(
        "constexpr int64_t token[] = { " + tokens + " };\n"
        "constexpr uint32_t letter[] = {0,0,0,0, " + letters + " };\n"
    )


if __name__ == "__main__":
    compile_table(Path(sys.argv[1]), Path(sys.argv[2]))
