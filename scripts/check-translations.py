#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Fails if an English source text or a German translation is missing, or if they differ in their
%1/%n place holders."""
import os
import re
import sys
import xml.etree.ElementTree as ET

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
used = set()
for folder in ("qml", "src"):
    for base, _, files in os.walk(os.path.join(ROOT, folder)):
        for name in files:
            with open(os.path.join(base, name), encoding="utf-8") as f:
                used |= set(re.findall(r'(?:qsTrId|qtTrId)\("([^"]+)"', f.read()))
bad = []
found = set()
for m in ET.parse(os.path.join(ROOT, "translations/harbour-cloudy-de.ts")).iter("message"):
    mid, source, tr = m.get("id"), m.findtext("source") or "", m.find("translation")
    found.add(mid)
    forms = [n.text or "" for n in tr.findall("numerusform")] or [tr.text or ""]
    if not source:
        bad.append(f"{mid}: no English source")
    if tr.get("type") == "unfinished" or not all(forms):
        bad.append(f"{mid}: no German")
    elif any(set(re.findall(r"%[n\d]", f)) != set(re.findall(r"%[n\d]", source)) for f in forms):
        bad.append(f"{mid}: place holders differ")
bad += [f"{i}: not in the catalogue (scripts/update-translations.sh)" for i in sorted(used - found)]
print("\n".join(bad) or f"{len(found)} texts, all in German and English")
sys.exit(bool(bad))
