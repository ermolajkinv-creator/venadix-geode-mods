"""Require the actual two-app inference test, not the standalone skipped case."""
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

for path in Path(sys.argv[1]).rglob("*.xml"):
    for testcase in ET.parse(path).getroot().iter("testcase"):
        if (testcase.get("name", "").startswith("actualOfflineAnswerAndPrivateSessionLifetime")
                and not any(child.tag in {"failure", "error", "skipped"} for child in testcase)):
            print("LocalMind returned a model reply to the browser; private chat cleanup passed.")
            sys.exit(0)
raise SystemExit("Missing successful cross-app instrumentation result")
