import sys
from pathlib import Path
import importlib.util
p=Path(__file__).resolve().parents[1]/"windows/pb626-uv-lab.py"
spec=importlib.util.spec_from_file_location("uv",p)
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
print(m.rail_path(m.props(Path(sys.argv[1]).read_bytes())))
