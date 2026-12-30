#!/bin/zsh
set -euo pipefail
cd "${0:A:h}"
dest="${1:A}"
zsh compile_controls.zsh "$dest"
src="${PWD:h:h:h:h:h}/Source/Aincrad"
clang++ -std=c++17 -Wall -Wextra -Werror -O3 -ffp-contract=off -I"$src" parity.cpp -o "$dest/compare"
"$dest/compare" > "$dest/native.txt"
node check_controls.cjs "$dest"
if (( $#>=2 ));then
  node probe_strands.cjs "$dest" "$2"
  node check_experiments.cjs "$dest" "$2"
fi

# A numerical match alone would let an older module ship to the local
# desk. Also verify the modules a clean checkout will actually install.
python3.13 -B - "${PWD:h:h:h:h:h}" "$dest" <<'PYTHON'
import sys
from pathlib import Path
sys.path.insert(0,str(Path(sys.argv[1])/'Editor'))
from derived_assets import CATALOG,matches
for name,record in CATALOG['controls'].items():
    if not matches(Path(sys.argv[2])/Path(name).name,record):
        raise SystemExit(f'Review {name} and its approved digest in Editor/DerivedAssets.json')
print('PASS clean Scale GM modules match both approved files')
PYTHON
