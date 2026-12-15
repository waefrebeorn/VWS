# VWS as an IDE suite

Goal, from the maintainer: VWS becomes the full IDE for making applications in
WuBuOS, and WuBuOS itself is built in VWS with the WuBuNOS compiler, running
inside WuBuOS. Wua is the language VWS is written in and the language apps are
written in; WuBuNOS is the compiler for the OS/kernel side.

## What exists today

- `.vws` **is** a `.wet` Wua script. One representation: the designer's view and
  the running app cannot drift, and saving re-emits handler bodies verbatim so
  user code is never clobbered (the `.frm` guarantee).
- The designer is `designer.wet`, a Wua applet over the .WET widget toolkit. It
  is driven headless by `build/test_vws_designer` (20 checks, green).
- `vws --list | --template <name> | --new <name> <out.vws>` renders templates
  to runnable `.wet` text. That is the entire current command surface
  (`vws_cli.c`, 104 lines).
- The document model is one C model shared by loader, emitter and designer
  (`vws_load.c`, `vws_emit.c`, `vws_form.c`), so a control added in Wua is a
  control the emitter writes and the loader reads back.

## What the IDE suite needs, in order

### M1 -- project and build/run, verifiable without a GUI

1. A project is a directory, not a file: `<name>/project.vws` (form + handlers),
   `<name>/app.wet` (entry), and a manifest naming the target.
2. `vws --run <project>` loads the project, builds the widget tree, and prints
   it (`id class left top w h text`) or runs it against a null surface. This is
   the check that the designer's save is a runnable program.
3. `vws --build <project> --target wubuos` produces the artifact the target
   consumes. For app targets that is the `.wet`/`.vws` plus its assets; for the
   OS target it is a WuBuNOS compilation, which is a different tool and a
   different seam (see M3).
4. Acceptance: take a template with `--new`, add a handler by hand, `--run`
   shows the tree including the new control, `--build` produces the artifact,
   and reloading the artifact's source through the loader gives the same tree.

### M2 -- the designer as an IDE, not a form painter

- Solution/project switching, multiple forms per project, and a project tree.
- A code-behind pane that edits handler bodies as text and re-emits them
  verbatim (already the save behaviour; it must also work when the pane is the
  only thing that changed).
- Diagnostics that point at `.vws`/`.wet` lines, using the same positions the
  runtime reports, so a build error and an edit error agree.
- Acceptance: the headless designer suite grows its checks to cover save/load
  round trip of a project with two forms and a handler edit, and still passes.

### M3 -- the WuBuOS target and the WuBuNOS seam

- WuBuOS is the Body (kernel/graphics, another repository); WuBuNOS is the
  compiler (HolyC, `repos/WuBuNOS`). VWS must not fork either: it drives them.
- The seam is a build op, not an embedded compiler: VWS shells the WuBuNOS
  driver the way it already shells a template generator, and surfaces the
  compiler's diagnostics with source positions mapped back to the `.vws`/`.wet`
  the user edited.
- Acceptance: a minimal WuBuOS source tree compiles through `vws --build` with
  the same result as invoking WuBuNOS directly, and a deliberate error produces
  a diagnostic naming the edited line.

### M4 -- inside WuBuOS

- The same IDE running on the OS it builds: the toolchain and the IDE both
  live there, so there is no cross-machine build step for the common case.
- Acceptance: VWS starts inside WuBuOS, opens a project, builds it with the
  in-OS WuBuNOS, and runs the result without leaving the machine.

## Order and why

M1 first because every later step depends on "a project is a thing that can be
built and run", and because `--run` gives a headless acceptance test for the
designer. M2 is the editor surface on top of that model. M3 is where the two
other repositories enter, and it must stay a build op so the IDE never owns a
compiler. M4 is the same system relocated, not a new one.

## Do not

- Do not add a second representation of a form (no `.vrx`, no parallel JSON).
  The file is the model; that is the whole reason the stack is circular.
- Do not let VWS embed WuBuNOS. Call it, map its diagnostics, report its
  exit status.
