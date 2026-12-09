# Item 12b plan - the filesystem is the third list

From `docs/PLAN/ITEM-12B-STUDY.md` at `740b5bb`.

## The rule

Every `.c` file under `components/qareen/src`, `interfaces` and `boards` is in one of two states:

1. named in the CMakeLists `SRCS` block, so the device build compiles it; or
2. included by name (`#include "x.c"`) from a source that is in that block, so it is compiled inside that source.

Anything else fails, naming the file and the two ways out. There is no exclusion file. An exclusion list with nothing
in it today is a hole that the first person in a hurry will use, and the tree already has one list like that
(`host-excluded.txt`, which is about the host build and has real rows).

## Why the filesystem and not the build

A post-build assertion reads the object list the build produced, so it can only confirm what the build already did; a
file missing from both lists produces no object to compare. The filesystem is the one place a new file is visible
before any list knows about it, which is the moment the row is about. The existing list-to-list comparison stays: it
catches a file dropped from one image but not the other, which the filesystem leg cannot see.

## What it does not prove

It does not prove the file compiles, that its symbols are used, or that the object reached the image. It proves the
file is in a list or inside a file that is. That is the whole claim, and the message says so.

## The empty case

A scan that finds no `.c` files, or a CMakeLists with no `SRCS` block, fails rather than passes: zero files measured
is a broken parse, not a clean tree.
