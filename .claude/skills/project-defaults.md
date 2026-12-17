# Defaults of the Project Facts — µOS++ IIIe Synthetic POSIX Architecture

<!--
DO NOT EDIT! Automatically generated from template file:
npm-packages-helper/templates/common/.github/skills/project-defaults-liquid.md;
put the project rules in .github/skills/project.md; see
.github/skills/README.md.
-->

The default values of the project facts that the skills read. The
headings are those of `.github/skills/project.md`; a heading that is
absent from `project.md` keeps the default below, and a heading that is
present extends it, or overrides it where the two disagree (a heading
that says "None", or "Not applicable", removes the default). Read this
file first, then `project.md`.

## Tests

- The project has no tests.

## Probes

The sources cannot be compiled alone: they need a port, the application
configuration (`<cmsis-plus/os-app-config.h>`), and the platform files.
Build the probe programs in the scratchpad folder, with the compiler
and the flags of a test of an existing test build folder (from its
`compile_commands.json` or its build rules), and link them with the
objects of that build, except those of the test itself. The build
folders are those of the tests of the RTOS, which link the port under
review; the command that builds and runs a probe in this way is given
under "Probes" in `project.md`.

## Generated Files

- The top-level `CMakeLists.txt` and `meson.build` are generated from
  `xcdl-package.jsonc` with `npm run xcdl-export`; they are never
  edited by hand (see the `xcdl` skill).
- The top-level common files, including the skills in
  `.github/skills/` (except `project.md`, the `project.md` files of the
  skill folders, and the skills that belong to this project only), come
  from the `npm-packages-helper` templates, and are regenerated with
  `npm run generate-top-commons`.

## Files Not to Commit

- The `node_modules/` and `xpacks/` folders, the build folders, and
  the `.tgz` packages.

## Review Documents

- None yet; the review reports are written to `maintenance/docs/`.

## Breaking Changes

- The public API (the public headers in
  `include/`), the behaviour that the documentation describes, and the
  minimum supported toolchains.

## Documentation Updates

- The project has no website.

## Paths

- The paths in the reports and in the issues are relative to the
  repository root.
