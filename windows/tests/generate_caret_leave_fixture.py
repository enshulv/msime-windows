"""Compile the production caret-leave teardown against doubles; no TIP registration."""

from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts'))
from fixture_source import extract_body


composition, output = map(Path, sys.argv[1:])
source = composition.read_text(encoding="utf-8")
marker = "HRESULT CMetasequoiaIME::_AbandonCompositionLeftByCaret("
start = source.index(marker)
signature = source[start:source.index("{", start)].strip().replace("_In_ ", "")
output.write_text(signature + "\n" + extract_body(source, marker) + "\n", encoding="utf-8")
