"""Qareen provisioning station, slice 1: verify an evidence case offline.

The station is a separate codebase from the firmware. It reads the layout the
device writes and checks it against the algorithm the device uses. Nothing here
runs on the device and nothing here is part of the firmware build.
"""

__version__ = "0.1.0"
