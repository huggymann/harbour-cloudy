#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Write translations from a Python dict file into a .ts file (after scripts/update-translations.sh).
Usage: scripts/fill-translations.py <dict.py> translations/harbour-cloudy-de.ts [base.ts]
The dict file defines DE = {id: text or [plural forms]} and optionally EN_PLURALS for the base .ts.
Strings missing from the dict stay unfinished and are listed."""
import sys
import xml.etree.ElementTree as ET

ns = {}
exec(open(sys.argv[1], encoding="utf-8").read(), ns)


def fill(path, table, only_plurals=False):
    tree = ET.parse(path)
    missing = []
    for m in tree.iter("message"):
        mid = m.get("id")
        tr = m.find("translation")
        if tr is None:
            tr = ET.SubElement(m, "translation")
        value = table.get(mid)
        if value is None:
            if not only_plurals:
                missing.append(mid)
            continue
        for child in list(tr):
            tr.remove(child)
        if isinstance(value, list):
            tr.text = None
            for form in value:
                ET.SubElement(tr, "numerusform").text = form
        else:
            tr.text = value
        tr.attrib.pop("type", None)
    tree.write(path, encoding="utf-8", xml_declaration=True)
    return missing


missing = fill(sys.argv[2], ns["DE"])
if len(sys.argv) > 3:
    fill(sys.argv[3], ns.get("EN_PLURALS", {}), only_plurals=True)
if missing:
    print("untranslated:", " ".join(missing))
print("ok")
