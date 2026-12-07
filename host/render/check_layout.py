#!/usr/bin/env python3
"""Assert docs/LAYOUT.md section 5 against a rendered frame.

Usage: check_layout.py <name.layout> <name.ppm>

The report is written by ./render beside each frame; the frame is the pixels.
Geometry is asserted from the report, and the two things a report cannot see -
ink in the panel margin, and a glyph running into its label - are asserted from
the pixels.
"""
import json, sys
from collections import Counter

KNOWN_D93 = set()  # empty: every frame passes T6 (D93)