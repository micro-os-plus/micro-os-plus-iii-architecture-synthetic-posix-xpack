[![GitHub issues](https://img.shields.io/github/issues/micro-os-plus/micro-os-plus-iii-architecture-synthetic-posix-xpack.svg)](https://github.com/micro-os-plus/micro-os-plus-iii-architecture-synthetic-posix-xpack/issues/)
[![GitHub pulls](https://img.shields.io/github/issues-pr/micro-os-plus/micro-os-plus-iii-architecture-synthetic-posix-xpack.svg)](https://github.com/micro-os-plus/micro-os-plus-iii-architecture-synthetic-posix-xpack/pulls)

# Maintainer info

## Project repository

The project is hosted on GitHub:

- <https://github.com/micro-os-plus/micro-os-plus-iii-architecture-synthetic-posix-xpack.git>

To clone the stable branch (`xpack`), run the following commands in a
terminal (on Windows use the _Git Bash_ console):

```sh
rm -rf ~/Work/micro-os-plus/micro-os-plus-iii-architecture-synthetic-posix-xpack.git && \
mkdir -p ~/Work/micro-os-plus && \
git clone \
  https://github.com/micro-os-plus/micro-os-plus-iii-architecture-synthetic-posix-xpack.git \
  ~/Work/micro-os-plus/micro-os-plus-iii-architecture-synthetic-posix-xpack.git
```

For development purposes, clone the `xpack-development` branch:

```sh
rm -rf ~/Work/micro-os-plus/micro-os-plus-iii-architecture-synthetic-posix-xpack.git && \
mkdir -p ~/Work/micro-os-plus && \
git clone \
  --branch xpack-development \
  https://github.com/micro-os-plus/micro-os-plus-iii-architecture-synthetic-posix-xpack.git \
  ~/Work/micro-os-plus/micro-os-plus-iii-architecture-synthetic-posix-xpack.git
```

## Prerequisites

A recent [xpm](https://xpack.github.io/xpm/), which is a portable
[Node.js](https://nodejs.org/) command line application.

## How to make new releases

### Release schedule

There are no fixed releases.

### Check Git

In the `micro-os-plus/micro-os-plus-iii-architecture-synthetic-posix-xpack` Git repo:

- switch to the `xpack-development` branch
- if needed, merge the `xpack` branch

There is no need to add a tag here; it will be added when the release is created.

### Increase the version

Update the `package.json` file: set the version of the next release,
with the `-pre` suffix, for example `3.0.0-pre`; the final version is
set later, by `npm version` (see below).

### Fix possible open issues

Check GitHub issues and pull requests:

- <https://github.com/micro-os-plus/micro-os-plus-iii-architecture-synthetic-posix-xpack/issues/>

and fix them; assign them to a milestone (like `3.0.0`).

### Regenerate `CMakeLists.txt`

The top `CMakeLists.txt` is generated from `xcdl-package.jsonc`; do not
edit it. After changing the sources, the include folders, or the
definitions, run `xpm run xcdl-export` and commit both files.

A change of a CMake target name is a breaking change, which requires a
new major version of this package and of the packages that link it.

### Update the `README*.md` files

Update the following files to reflect the changes
related to the new version:

- `README-MAINTAINER.md`
- `README.md`

### Update `CHANGELOG.md`

- run `npm run update-changelog`, which adds to `CHANGELOG.md` the
  commits more recent than the latest one already listed, as
  `- <hash> <subject>` items, under a `## <date>` heading
- open the `CHANGELOG.md` file, and check if all previous fixed
  issues are in; edit the items if needed
- commit with a message like _prepare v3.0.0_

### Push changes

- commit and push

### Commit the new version

- select the `xpack-development` branch
- commit all changes
- run `npm run npm-pack` and check the content of the package, which
  should list only `package.json`, `README.md`, `LICENSE`,
  `CHANGELOG.md`, `CMakeLists.txt`, `xcdl-package.jsonc`, and the
  `include/`, `src/`, and `libucontext/` folders; if other files are listed,
  adjust `.npmignore`
- `npm version 3.0.0`
- the `postversion` npm script should push to origin and update tags

### Update the stable branch

When the package is considered stable:

- with a Git client (VS Code is fine)
- merge `xpack-development` into `xpack`
- push to GitHub
- select `xpack-development`
