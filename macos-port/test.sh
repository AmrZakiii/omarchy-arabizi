#!/usr/bin/env bash
set -euo pipefail

cd -- "$(dirname -- "$0")"
BIN="./arabizi"

if [[ ! -x "$BIN" ]]; then
    echo "FAIL: $BIN not found or not executable. Build first with cmake." >&2
    exit 1
fi

TMP_HOME="$(mktemp -d)"
trap 'rm -rf -- "$TMP_HOME"' EXIT

pass=0
fail=0

check_stdin() {
    local label="$1"
    local input="$2"
    local expected="$3"
    local actual
    actual="$(printf '%s\n' "$input" | env HOME="$TMP_HOME" "$BIN")"
    if [[ "$actual" == "$expected" ]]; then
        printf 'PASS  %-26s %s -> %s\n' "$label" "$input" "$actual"
        pass=$((pass + 1))
    else
        printf 'FAIL  %-26s input=%q expected=%q got=%q\n' "$label" "$input" "$expected" "$actual" >&2
        fail=$((fail + 1))
    fi
}

check_args() {
    local label="$1"
    local expected="$2"
    shift 2
    local actual
    actual="$(env HOME="$TMP_HOME" "$BIN" "$@")"
    if [[ "$actual" == "$expected" ]]; then
        printf 'PASS  %-26s args(%s) -> %s\n' "$label" "$*" "$actual"
        pass=$((pass + 1))
    else
        printf 'FAIL  %-26s args=(%s) expected=%q got=%q\n' "$label" "$*" "$expected" "$actual" >&2
        fail=$((fail + 1))
    fi
}

# 1. Core Arabizi -> Arabic pairs from omarchy-arabizi's tests/fixtures & seed data
check_stdin "phrase: greeting"        "salam 3aleikom"             "سلام عليكم"
check_stdin "phrase: question mark"   "ezayak ya 7abibi?"          "إزيك يا حبيبي؟"
check_stdin "phrase: prompt example"  "ana 3ayez a7ki 3araby"      "أنا عايز أحكي عربي"
check_stdin "phrase: el join"         "saba7 el 5eir"              "صباح الخير"
check_stdin "phrase: w join"          "kol sana w enta tayeb"      "كل سنة وأنت طيب"
check_stdin "phrase: mixed English"   "thank you 7abibi"           "thank you حبيبي"
check_stdin "phrase: time literal"    "elsa3a 12:30"               "الساعة 12:30"
check_stdin "phrase: apostrophe 3'"   "3andi sho3'l badry"         "عندي شغل بدري"
check_stdin "digits: 2 as qaf"        "2oleely 7aga"               "قوليلي حاجة"
check_stdin "digits: 2 as hamza"      "so2al"                      "سؤال"
check_stdin "digits: 4/8"             "4o8l"                       "شغل"
check_stdin "digits: 6"               "6ayyeb"                     "طيب"
check_stdin "digits: 9/7"             "9a7"                        "صح"
check_stdin "digits: identifier"      "USB3 4K 5G 2FA"             "USB3 4K 5G 2FA"
check_stdin "ending: eb3atlo"         "eb3atlo"                    "ابعتله"
check_stdin "ending: eb3atlha"        "eb3atlha"                   "ابعتلها"
check_stdin "ending: eb3atholy"       "eb3atholy"                  "ابعتهولي"

# 2. Command-line arguments mode
check_args "args: two words"          "أنا عايز"                   ana 3ayez
check_args "args: single phrase"      "إزيك يا حبيبي؟"             "ezayak ya 7abibi?"

# 3. Already-Arabic passthrough & mixed Arabic + Arabizi
check_stdin "arabic: passthrough"     "مرحبا بكم في القاهرة"       "مرحبا بكم في القاهرة"
check_stdin "arabic: mixed"           "ana بحب 3araby!"            "أنا بحب عربي!"

# 4. Preserve spaces, punctuation, and newlines
multiline_in=$'  salam  3aleikom!\n\nana 3amel eh?\n(12.50)'
multiline_exp=$'  سلام  عليكم!\n\nأنا عامل إيه؟\n(12.50)'
multiline_got="$(printf '%s' "$multiline_in" | env HOME="$TMP_HOME" "$BIN")"
if [[ "$multiline_got" == "$multiline_exp" ]]; then
    printf 'PASS  %-26s multiline + spaces + punctuation preserved\n' "format: multiline"
    pass=$((pass + 1))
else
    printf 'FAIL  %-26s expected=%q got=%q\n' "format: multiline" "$multiline_exp" "$multiline_got" >&2
    fail=$((fail + 1))
fi

# 5. Data path fallback order: $ARABIZI_DATA and ~/.local/share/arabizi
ISO_DIR="$TMP_HOME/isolated"
mkdir -p "$ISO_DIR"
cp "$BIN" "$ISO_DIR/arabizi"

got_env="$(env -u ARABIZI_PERSONAL HOME="$TMP_HOME" ARABIZI_DATA="$PWD/data" "$ISO_DIR/arabizi" 2oleely)"
if [[ "$got_env" == "قوليلي" ]]; then
    printf 'PASS  %-26s $ARABIZI_DATA lookup -> %s\n' "data: ARABIZI_DATA" "$got_env"
    pass=$((pass + 1))
else
    printf 'FAIL  %-26s expected=%q got=%q\n' "data: ARABIZI_DATA" "قوليلي" "$got_env" >&2
    fail=$((fail + 1))
fi

mkdir -p "$TMP_HOME/.local/share/arabizi"
ln -s "$PWD/data/dictionary.tsv.idx" "$TMP_HOME/.local/share/arabizi/dictionary.tsv.idx"
ln -s "$PWD/data/dictionary.tsv.idx.da" "$TMP_HOME/.local/share/arabizi/dictionary.tsv.idx.da"
ln -s "$PWD/data/arabizi.tsv" "$TMP_HOME/.local/share/arabizi/arabizi.tsv"
ln -s "$PWD/data/egyptian.tsv" "$TMP_HOME/.local/share/arabizi/egyptian.tsv"

got_home="$(env -u ARABIZI_DATA -u ARABIZI_PERSONAL HOME="$TMP_HOME" "$ISO_DIR/arabizi" 2oleely)"
if [[ "$got_home" == "قوليلي" ]]; then
    printf 'PASS  %-26s ~/.local/share/arabizi lookup -> %s\n' "data: HOME fallback" "$got_home"
    pass=$((pass + 1))
else
    printf 'FAIL  %-26s expected=%q got=%q\n' "data: HOME fallback" "قوليلي" "$got_home" >&2
    fail=$((fail + 1))
fi

# 6. Personal spellings override
mkdir -p "$TMP_HOME/.config/arabizi"
printf 'zizoosh\tزيزوش\n' > "$TMP_HOME/.config/arabizi/personal.tsv"
got_personal="$(env HOME="$TMP_HOME" "$BIN" zizoosh)"
if [[ "$got_personal" == "زيزوش" ]]; then
    printf 'PASS  %-26s personal.tsv override -> %s\n' "personal: override" "$got_personal"
    pass=$((pass + 1))
else
    printf 'FAIL  %-26s expected=%q got=%q\n' "personal: override" "زيزوش" "$got_personal" >&2
    fail=$((fail + 1))
fi

echo "---"
echo "Passed: $pass, Failed: $fail"
[[ "$fail" -eq 0 ]]
