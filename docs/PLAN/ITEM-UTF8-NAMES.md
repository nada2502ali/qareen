# A folder that ends early: the API encoding, and the name the page shortens

## What the encoding decides

FatFs converts each name through the selected codepage when the API encoding is ANSI/OEM. A name it cannot
represent in that codepage does not come back as an error: it comes back as an empty string. `vfs_fat_readdir_r`
treats an empty name as the end of the directory, sets `*out_dirent = NULL`, and returns success. The caller
sees a normal end of listing. Every entry behind that name is gone, no error is raised, and nothing is logged.

The Files page reaches that path directly: `app_files.c` opens the directory with `opendir` and walks it with
`readdir`. So on a card holding an Arabic-named file, the page shows a folder that is shorter than it is, and
the only way to find out is to look at the card on something else.

`CONFIG_FATFS_API_ENCODING_UTF_8=y` removes the conversion. A name is a byte sequence the driver passes
through, so a name in Arabic is a row like any other.

## The second defect, which the encoding change exposes

`fit_name` measures a name in pixels and shortens it with `snprintf`'s precision, which counts bytes. On the
card as it was configured, every character was one byte, so a byte count and a character count agreed by
accident. Under UTF-8 they stop agreeing, and the cut lands inside a character: the label ends in a fragment
no font can draw. That is why the fix is in the same commit as the config line - the config is what makes the
cut wrong.

The cut now skips any length whose next byte is a UTF-8 continuation byte, so the stem is always a whole
number of characters. The extension is preserved as before.

## What is proved, and what is not

Two directions, on the real code, in this order:

1. **Red, before the fix.** `check_utf8names.py` against the frame rendered by the pre-fix tree:
   `the frame record is not valid UTF-8 at byte 2070 - a name was cut inside a character`. The renderer's own
   log shows the same fragment: the label ends in the middle of the last character.
2. **Green, after the fix.** The same check on the same frame from the fixed tree: 12 labels, the Arabic name
   shortened on a character boundary to `تقرير-التقييم-الأ....txt`, the three entries created behind it still
   on the frame, both configs UTF-8.

The check also asserts the encoding in `sdkconfig` and `sdkconfig.sim`, so a later change that puts ANSI/OEM
back is a red rather than a quiet return of the original behaviour.

**Not proved, and it cannot be proved from here:** that the driver stops ending the listing early. The host
renderer lists a real directory through the host libc and never goes near FatFs, so a host test of that
behaviour would pass for the wrong reason. The gate holds the config that governs it and the code that
survives it; the driver's behaviour itself is read from the source, not measured on a card. There is no board
here to measure it on.

## The fixture

`HB_FILES_UTF8=1` renders the Files page over its own root, `/tmp/hb-scene-utf8`, cleared before each render so
a leftover row cannot make a count right about a directory nobody meant to render. Four entries, the long
Arabic name second, three created behind it. The name is long enough that the box forces a cut; without the
cut the check would pass on a page that never shortened anything.
