#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
#
# `reuse --include-submodules lint` for this repository, with one exception.
# Apache-2.0 (ESP-IDF and its USB host components) and BSD-3-Clause (the
# BMI270 driver that badge-bsp brings) are licences of code that the
# component manager downloads at build time: no file here uses them, so
# `reuse lint` calls their texts unused. The texts must stay in LICENSES/,
# because tools/mklicense.sh puts them into metadata/LICENSE, which goes
# with the binary. Everything else must be compliant.
#   tools/reuse-check.sh          (needs reuse; CI: pipx run reuse==6.3.0)

set -euo pipefail
cd "$(dirname "$0")/.."
REUSE=${REUSE:-reuse}

for l in Apache-2.0 BSD-3-Clause; do
    test -f "LICENSES/$l.txt" || { echo "LICENSES/$l.txt is missing"; exit 1; }
done

# reuse lint exits 1 on any finding: the check below decides.
report=$($REUSE --include-submodules lint --json || true)
printf '%s' "$report" | python3 -c '
import json, sys
DOWNLOADED_ONLY = {"Apache-2.0", "BSD-3-Clause"}
report = json.load(sys.stdin)
problems = {k: v for k, v in report["non_compliant"].items() if v}
unused = set(problems.pop("unused_licenses", []))
if unused - DOWNLOADED_ONLY:
    problems["unused_licenses"] = sorted(unused - DOWNLOADED_ONLY)
if problems:
    print(json.dumps(problems, indent=2))
    sys.exit(1)
print("REUSE: compliant (%d files)" % report["summary"]["files_total"])
'
