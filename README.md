# Spine2Dump
Turn jumbled **Spine2D** rips into their correct sprites.

Supports Spine `3.5`, `3.6`, `3.7`, `3.8`, `4.0`, `4.1`, `4.2`, and `4.3`.

<div>
  <img src=".github/resources/explain_sprite.png" width="1024" alt="preview">
</div>


## Usage

```shell
# Input should always be a directory containing .skel, .atlas, and .png

# Inspect spine, list and validate the assets, print skeleton info, animations, and expression candidates
spine2dump inspect ./assets

# Dump spine animation frames as numbered PNGs
spine2dump dump ./assets -o ./output --animation idle --start 0 --end 2 --fps 30

# Export 2 seconds of the idle animation as video or GIF
spine2dump dump ./assets -o ./output --animation idle --start 0 --end 2 --fps 30 --format video

# Use a different video codec when needed
spine2dump dump ./assets -o ./output --animation idle --format video --codec ffv1

# Render one still per expression attachment instead of animation frames
spine2dump dump ./assets -o ./output --stills

# Hide slots or attachments by name while dumping
spine2dump dump ./assets -o ./output --animation idle --hide background --hide bg_*

# Crop all frames of an animation to one shared box with 8px padding
spine2dump dump ./assets -o ./output --animation idle --trim-mode animation --trim-padding 8

# Render onto a 1024x1024 canvas with an extra 1.5x scale
spine2dump dump ./assets -o ./output --size 1024 --scale 1.5

# Render onto a non-square canvas and crop transparent borders
spine2dump dump ./assets -o ./output --width 1280 --height 720 --trim
```

## Expressions

Spine does not have one universal "expression" asset type. Depending on the rig, expressions may be separate animations, skins, slots, or attachment variants. The included sample stores expressions as attachments on the `00_Default` slot (`01_nomal`, `02_respond`, `03_smile`, ...).

```shell
# List the detected expression candidates (part of `inspect`)
spine2dump inspect ./assets

# Render one still per detected expression candidate
spine2dump dump ./assets -o ./output --stills
```

<details>
  <summary>Command Line</summary>

### `spine2dump --help`

| Command             | Description                                                                             |
|---------------------|-----------------------------------------------------------------------------------------|
| `inspect`           | Scan + validate atlas pages, print skeleton info, animations, and expression candidates |
| `dump`              | Dump animation frames, or one still per expression (`--stills`)                         |
| `--help`            | Print help                                                                              |

---

### `spine2dump dump <asset-dir> --help`

| Option                        | Description                                                               | Default                      |
|-------------------------------|---------------------------------------------------------------------------|------------------------------|
| `-o`, `--output <output-dir>` | Output directory for the dumped images                                    |                              |
| `--stills`                    | Render one still per expression attachment instead of animation frames    |                              |
| `--animation <name>`          | Animation name to dump                                                    |                              |
| `--start <seconds>`           | Start time in seconds                                                     | `0`                          |
| `--end <seconds>`             | End time in seconds                                                       |                              |
| `--fps <value>`               | Frames per second                                                         | `30`                         |
| `--size <px>`                 | Square output canvas size                                                 |                              |
| `--width <px>`                | Output canvas width                                                       |                              |
| `--height <px>`               | Output canvas height                                                      |                              |
| `--scale <value>`             | Render scale multiplier applied after fit                                 | `1.0`                        |
| `--trim`                      | Crop transparent borders per image                                        |                              |
| `--trim-mode <mode>`          | Animation crop behavior                                                   | `none`, `frame`, `animation` |
| `--trim-padding <px>`         | Padding kept around trimmed bounds                                        | `0`                          |
| `--crop <x,y,width,height>`   | Manual crop rectangle after rendering                                     |                              |
| `--hide <pattern>`            | Hide matching slot or attachment names; repeatable, supports `*` wildcard |                              |
| `--alpha-threshold <0-255>`   | Minimum alpha counted as visible                                          |                              |
| `--compression <preset>`      | PNG compression preset (all lossless)                                     | `fast`, `balanced`, `small`  |
| `--format <format>`           | Animation output format                                                   | `image`, `gif`, `video`      |
| `--codec <codec>`             | Video codec                                                               | `h264`, `mpeg4`, `ffv1`      |
| `--help`                      | Print help                                                                |                              |

The animation/time options (`--animation`, `--start`, `--end`, `--fps`, `--trim-mode`) are ignored in `--stills` mode. Media formats are only supported for animation dumps. `--codec` only applies to `--format video`.

</details>

## Building

> [!IMPORTANT]
> Starting with Spine 4.3, `spine-c` wraps `spine-cpp`. Building Spine2Dump with 4.3 support requires a compiler that supports C++17 or later.

1. Install [xmake](https://xmake.io) and [Clang](https://clang.llvm.org)
2. Clone this repository
```sh
git clone https://github.com/Deathemonic/Spine2Dump
cd Spine2Dump
```
3. Build using `xmake`
```sh
xmake f -y
xmake
```

The executable is generated at `build/<platform>/<arch>/release/spine2dump`.

### Build options
```sh
# Static release binary
xmake f --static=y
# Disable in-process FFmpeg media export
xmake f --ffmpeg=n
# Enable GPL FFmpeg codecs (e.g. x264)
xmake f --gpl=y
```

### Contributing
Don't like my [shitty code](https://www.reddit.com/r/programminghorror) and what to change it? Feel free to contribute by submitting a **pull request** or **issue**. Always appreciate the help.

### Acknowledgement
- [EsotericSoftware/spine-runtimes](https://github.com/EsotericSoftware/spine-runtimes)
