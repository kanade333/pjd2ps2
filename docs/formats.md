# File formats of the game

Read from the files of one image of `ULJM-05472`, version 1.01. A guide to finding your way around `outils/`.

## AFS archives (`USRDIR/media/afs`)
| Archive | Files | Contents |
|---|---|---|
| `DivaDataList.afs` | 1,757 | 935 IGB, 355 PNG, 99 ADX, text files of the image sheets |
| `DivaScriptList.afs` | 96 | `.dsc` scripts: 32 songs x 3 difficulties |
| `DivaSoundList.afs` | 73 | `.aix` music |

The names are cut (often at 15 characters), hence duplicates. On extraction, the first one keeps its name and the following ones get
their number in front.

## IGB (Alchemy, version 8)
Little-endian, self-describing. Reader: `outils/igb.py`.

Header of 12 integers: size and count for the entries, classes, objects, memories, types, then the signature `0xFADA` and the version
`0xF0000008`. The top 4 bits tell which sections exist (31: root list, 30: external folders, 29: shared entries,
28: names of the memory pools).

Sections, in order and without padding between them:
1. shared strings (size, count, then length + text);
2. field types;
3. memory alignment names;
4. classes: name, parent, fields (type, slot, size);
5. external folders (if bit 30), names of the memory pools;
6. directory entries, 16-bit index table, number of the root list;
7. objects, then memory blocks (rounded up to 4 bytes).

A reference is a number in the common objects + memories table. Each field is rounded up to 4 bytes.

### Geometry
- `igVertexArray1_1`: slot 2 = 20 pointers (0 position 3f, 1 normal 3f, 2 color RGBA8, 11 UV 2f), slot 3 = number of vertices,
  slot 7 = 2 float weights, slot 8 = 2 bone indices.
- `igGeometryAttr1_5`: slot 6 = primitive (3 triangles, 4 strip), slot 13 = strip lengths.
- `igBlendMatrixSelect`: palette of 8 bones at most for the skinned pieces.
- `igModelViewMatrixBoneSelect`: rigid piece, vertices already in the space of the bone.
- `igMorphInstance`: base + position offsets per target. Index list terminated by `0x40000000`.

### Textures
`igImage`: 2 width, 3 height, 11 format, 13 pixels, 17 palette, 19 bytes per row, 22 original name.
- 65536: 8-bit with palette (almost all of them); 65537: 4-bit with palette; 5: 24-bit RGB; 7: 32-bit RGBA.
- Palettes in 32-bit RGBA. Pixels stored in rows.

### Skeleton and animation
- Row vectors (`v' = v * M`), translation in the last row.
- Quaternions (x, y, z, w) conjugated with respect to the usual convention.
- A translation track **replaces** that of the skeleton.
- Times in nanoseconds on 64 bits, one key every 1/30 s.
- The head has its own skeleton, attached to the `head` bone of the body. Three variants per song, depending on the hairstyle.
- `igTransformSequence1_5`: slots 2 T, 3 R, 4 S, 11 times, 12/13/14 control points, 15 channels present, 16 interpolation
  (0 step, 1 linear, 2 Bezier, 3 arc), 17 offset, 18 duration, 10 pivot, 8 playback (0 loop, 1 stays on the last key, 2 back and
  forth, 3 continuous loop).
- `igTransform` slot 9 = 9: the matrix moves the **texture**, not the vertices.
- Stages deformed by bones: `igVertexBlendStateAttr`, `igVertexBlendMatrixListAttr`, `igJoint` slot 11 (inverse) and 12 (matrix
  number).
- `igSceneInfo`: slot 5 root, slot 9 duration. Blending (4, 1) additive, (4, 5) normal.

## `.dsc` scripts
A sequence of 32-bit integers: a code, then its parameters. Same language as the later DIVA games, but with fewer parameters:
`outils/dsc.py` finds their number by itself, by looking for the one that allows all the scripts to be read to the end.
- `TEMPS` (time): 1/100,000 s.
- `NOTE`: type 0-3, x, y (thousandths of a pixel, 480 x 272 image), angle (thousandths of a degree), distance, amplitude, frequency.
- `MESURE` (bar): BPM and time signature, hence the flight duration of the notes: 60 / BPM * (time signature + 1).
- `MAIN` (hand): side (0 left, 1 right), pose 0 to 6 = morph target.
- `BOUCHE` (mouth), `YEUX` (eyes), `EXPRESSION`, `REGARD` (gaze): targets of the face, see `ps2/src/visage.c`.

## Sound
`.aix` = two 44.1 kHz stereo ADX tracks: instrumental and vocals alone, to be mixed. See `outils/musique.py`.

## Image sheets
`xxx.png` + `xxx_log.txt`: name of the image, dimensions, number of elements, then `name x y width height`. A full-screen image
(480 x 272) is centered in 512 x 512, at (16, 120).

## Sizes
The character is about 4,500 triangles, 40 matrices and 4 textures; the heaviest stage, 41,000 triangles and 3.7 MB; the longest
dance, 3 MB. Textures with 4-bit and 8-bit palettes are native formats of the PS2.
