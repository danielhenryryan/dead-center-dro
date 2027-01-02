#!/usr/bin/env bash
# Checks to run before anything is pushed to the public repository:
#   1. no secrets or personal content, in the files or anywhere in the history
#   2. static analysis of the C code
# Exits non-zero if anything is found.
set -uo pipefail
cd "$(dirname "$0")/.."
failed=0

# Generated data (fonts, logo) is megabytes of hex and holds no text; this file
# holds the search patterns themselves.
skip=':!ui/fonts/*.c :!ui/images/*.c :!tools/security_check.sh'

# name|pattern   (extended regular expressions, case-insensitive)
checks='
home folder path|/Users/[a-z0-9._-]+|/home/[a-z0-9._-]+/|[a-z]:\\\\Users\\\\
email address|[a-z0-9._%+-]+@[a-z0-9-]+(\.[a-z0-9-]+)*\.[a-z]{2,}
private key|-----BEGIN [A-Z ]*PRIVATE KEY-----
access token|gh[pousr]_[a-z0-9]{30,}|github_pat_[a-z0-9_]{30,}|AKIA[0-9A-Z]{16}|xox[baprs]-[a-z0-9-]{10,}|sk-[a-z0-9_-]{20,}
password or key in code|(password|passwd|secret|api[_-]?key|auth[_-]?token|psk|ssid)["'"'"']?[[:space:]]*[:=][[:space:]]*["'"'"'][^"'"'"']{4,}["'"'"']
machine serial number|serial([[:space:]]*(no|num|number))?[^a-z0-9]{0,6}[0-9]{5,}
'

# Email addresses that are meant to be public.
allowed='users\.noreply\.github\.com|noreply@github\.com'

scan() { # $1 = what is being searched, stdin = text
    local text found
    text=$(cat)
    while IFS='|' read -r name pattern; do
        [ -z "$name" ] && continue
        found=$(printf '%s\n' "$text" | grep -E -i -n -e "$pattern" | grep -E -v "$allowed" | head -5)
        if [ -n "$found" ]; then
            echo "FOUND ($name) in $1:"
            printf '%s\n' "$found" | cut -c1-160 | sed 's/^/    /'
            failed=1
        fi
    done <<<"$checks"
}

echo "== Secrets and personal content: tracked files"
# shellcheck disable=SC2086
scan "tracked files" < <(git grep -I -h -e '' -- . $skip 2>/dev/null)

echo "== Secrets and personal content: commit history"
# shellcheck disable=SC2086
scan "history" < <(git log -p --all --format='commit %H%nAuthor: %an <%ae>%n%B' -- . $skip 2>/dev/null | grep -E '^(\+|Author:|commit |    )')

echo "== Commit authors use a no-reply address"
authors=$(git log --all --format='%ae%n%ce' 2>/dev/null | sort -u | grep -E -v "$allowed")
if [ -n "$authors" ]; then
    echo "FOUND commits with a personal address:"
    printf '%s\n' "$authors" | sed 's/^/    /'
    failed=1
fi

echo "== Files that should never be committed"
bad=$(git ls-files | grep -E -i '(^|/)(\.env|id_rsa|.*\.pem|.*\.key|.*\.p12|secrets?\..*|sdkconfig|.*settings\.bin)$')
if [ -n "$bad" ]; then
    echo "FOUND:"
    printf '%s\n' "$bad" | sed 's/^/    /'
    failed=1
fi

if command -v gitleaks >/dev/null 2>&1; then
    echo "== gitleaks"
    gitleaks detect --no-banner --redact || failed=1
else
    echo "== gitleaks not installed here (it runs in CI); skipped"
fi

if command -v cppcheck >/dev/null 2>&1; then
    echo "== Static analysis (cppcheck)"
    cppcheck --quiet --std=c11 --enable=warning,portability,performance --inline-suppr \
        --error-exitcode=1 --suppress=missingIncludeSystem --suppress=missingInclude \
        -I core/include core/src ui/dc_ui.c ui/dc_ui_spindle.c ui/dc_ui_setup.c ui/dc_ui_wifi.c sim/main.c tests || failed=1
else
    echo "== cppcheck not installed; skipped"
fi

if [ "$failed" -eq 0 ]; then
    echo "All checks passed."
else
    echo "CHECKS FAILED. Do not push until the findings above are fixed."
fi
exit "$failed"
