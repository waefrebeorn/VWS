# VWS — Visual WuBu System

**WuBu's Visual Basic.** A form designer and code-behind editor over the
[.WET](https://github.com/waefrebeorn/WET) applet framework.

VB's real contribution was never the language — it was the **loop**: drag a
control onto a form, double-click it, write the handler, F5. That is what VWS
slerms. The language is **Wua** (slerm-Lua 5.4 syntax on the `wb_lv` engine —
already the .WET surface; there is no PUC Lua anywhere in this stack); VWS
adds the designer.

> **~WuBu~ AGI** — one system, many repositories. This is the **forms designer**. The Body is [WuBuOS](https://github.com/waefrebeorn/WuBuOS), the Brain wubuwizard, the Compiler WuBuNOS.

## The file model

A `.vws` file **is** a `.wet` Wua script. One representation, runnable and
editable — VB's `.frm` model.

```wua
function Button1_Click(self)
  wet.messagebox('hi', 'Form1')
end

wet.applet {
  title = 'Form1',
  width = 400, height = 300,
  content = wet.canvas {
    children = {
      wet.button { id='Button1', left=24, top=40, w=100, h=28, text='OK' },
    }
  }
}
```

Because the file is Wua, **the designer's view and the running app cannot
drift**: loading runs the file through .WET and walks the built widget tree;
saving emits Wua. There is no separate `.vrx` to deserialise.

Handler bodies are recovered from the source and re-emitted **verbatim**, so
saving from the designer never clobbers user code. That is the `.frm` guarantee
and it is enforced by a test.

## Layout

Position is absolute, which is VB's model: a form emits a `wet.canvas` with
`left`/`top` and an explicit `w`/`h` on each child. The whole form reflows as a
group; individual controls stay where the designer put them.

## What is here

| File | Owns |
|---|---|
| `vws_form.c` | the document model and the designer edits (add, move, resize, remove, z-order, hit-test, palette, per-class fields, event wiring) |
| `vws_emit.c` | turning a document into a Wua script (title, geometry, per-class properties, events; handler bodies verbatim) |
| `vws_load.c` | running a file through .WET and walking the tree back into a document (title, per-class properties) |
| `vws_wua.c` | the Wua face of the document (`vws.*`) the designer script drives; `vws_lua.*` is a compat shim |
| `vws_templates.c` | the template library (pure C11, no Wua/.WET) behind the CLI |
| `designer.wet` | the designer applet itself, written in Wua over .WET |
| `vws_selftest.c` | the round trip (incl. per-class properties) and the designer edits |
| `vws_designer_test.c` | the designer applet built for real over the document model |
| `vws_templates_test.c` | every template emits and loads back through the real loader |

## Building

Inside WuBuOS this repo is a submodule (`src/gui/vws`) beside WET
(`src/gui/wet`), and `make test` there is the workflow gate. Standalone:

```bash
git clone https://github.com/waefrebeorn/WET ../WET   # sibling; vendors Wua
git -C ../WET submodule update --init --recursive
make test                               # or: make WET=/path/to/WET test
```

72 checks (document model, hit-testing and z-order, the palette, the emitter
including Wua string escaping, the **round trip** including per-class
properties and the form title, handler-body preservation, failure paths),
20 designer-applet checks, and 10 template checks.

## Status

The document model, emitter, loader and the designer applet (`designer.wet`,
hosted in WuBuOS as `src/apps/vws_designer.c`) are proven end to end: the
designer builds its own chrome from the framework it designs, edits the same
C document the loader/emitter use, and every per-class design property
(checked, password, wrap, value/minimum/maximum, selected, items, src) plus
the form title round-trips through a real .WET load.

## Standard

- **Layer:** VWS form designer (GUI tool)
- **Build:** `make`
- **Verify:** `make test`
- **Docs:** no `docs/` yet -- the parent's `docs/compendium/04-roadmap/submodule-standard.md` is the front door
- **Provenance:** own C11; no vendored third-party source without a note

Part of the ~WuBu~ tree: this repository is held to the same conventions as the
parent. See the parent's `docs/compendium/04-roadmap/submodule-standard.md` for the
checklist and why each item exists.

## Dependency: the .WET toolkit (one copy, never a vendored second)

Zero dependencies outside the WuBu tree: no PUC Lua, no third-party code.
This repo builds against the WET toolkit WuBuOS links — a sibling clone
standalone, or the `src/gui/wet` submodule inside WuBuOS — which vendors Wua
under `externals/wua`. One condition drives this: an earlier vendored copy of
WET+wua inside this repo fell one commit behind, so a fix made upstream was
invisible here and a Wua API was missing entirely. Never vendor a second copy.

    git clone https://github.com/waefrebeorn/WET ../WET     # beside this repo, or
    make WET=/path/to/WET test

If the toolkit is missing, `make` stops with the path it looked for, by name -- it does not
quietly build an older copy.
