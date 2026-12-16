# VWS -- Visual WuBu System
#
# WuBu's Visual Basic: a form designer and code-behind editor over the .WET
# applet framework.  The language is Wua (slerm-Lua 5.4 syntax on the wb_lv
# engine -- NOT PUC Lua); VWS adds the LOOP.
#
#   make test      build and run the suite
#
# A .vws file IS a .wet Wua script, so there is no separate design format to
# keep in sync.
#
# Dependencies: none outside the WuBu tree.  This repo builds against the
# WET toolkit (a sibling clone, or the WuBuOS submodule at src/gui/wet),
# which vendors Wua under externals/wua.  No PUC Lua, no third-party code.

CC      ?= cc
CFLAGS  ?= -O0 -g -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra
LDLIBS  ?= -lm

# Which WET?  Inside WuBuOS, ../WET is the toolkit the rest of the OS links,
# so prefer it -- building a second copy is how this repo silently drifted
# one commit behind (see docs: vendor drift). Cloned on its own, pass the
# sibling WET clone explicitly.  Override either way:
#   make WET=/path/to/WET test
WET ?= ../WET
WUA ?= $(WET)/externals/wua/src

# One copy, or none: if the toolkit is missing, say so by name rather than
# silently compiling an older copy.
ifeq ($(wildcard $(WET)/wet_widget.c),)
$(error no .WET toolkit at WET=$(WET); clone waefrebeorn/WET beside vws or pass WET=/path/to/WET)
endif
# Wildcard, not a hand list: a new wb_lv_*.c in the submodule must not drift
# out of a Makefile copy in each repo.  (.d dep files are not .c.)
# Current Wua charges its arena to the WuBuHIVE budget vendored at
# thirdparty/wubuhive inside the submodule: wb_budget.c + include path.
HIVE := $(WET)/externals/wua/thirdparty/wubuhive
WUA_SRCS := $(wildcard $(WUA)/wb_lv_*.c) $(HIVE)/src/wb_budget.c
CFLAGS += -I$(HIVE)/include

WET_SRCS := $(WET)/wet_widget.c $(WET)/wet_layout.c $(WET)/wet_render.c \
            $(WET)/wet_backend_vbe.c $(WET)/wet_controls.c $(WET)/wet_app.c \
            $(WET)/wet_input.c $(WET)/wet_wua.c

VWS_SRCS := vws_form.c vws_emit.c vws_load.c vws_templates.c

# The template library is PURE C11 over stdlib: the CLI links it alone, with
# no Wua and no .WET, so the IDE can do the same and get identical output.
VWS_TEMPLATE_SRCS := vws_templates.c

VWS_WUA_SRCS := vws_form.c vws_emit.c vws_load.c vws_templates.c vws_wua.c

.PHONY: all test clean
all: build/test_vws build/test_vws_designer build/test_vws_templates build/test_vws_nest build/vws build/vws_run

build:
	mkdir -p build

build/test_vws: vws_selftest.c $(VWS_SRCS) $(WET_SRCS) $(WUA_SRCS) \
                $(WET)/hosted/vbe_shim.c | build
	$(CC) $(CFLAGS) -I. -I$(WET) -I$(WUA) $^ $(LDLIBS) -o $@

# The designer applet: .WET + VWS in one interpreter.
build/test_vws_designer: vws_designer_test.c $(VWS_WUA_SRCS) $(WET_SRCS) \
                         $(WUA_SRCS) $(WET)/hosted/vbe_shim.c | build
	$(CC) $(CFLAGS) -I. -I$(WET) -I$(WUA) $^ $(LDLIBS) -o $@

# The template library's gate: every template emits, loads back through the
# real designer loader, and matches its own data.
build/test_vws_templates: vws_templates_test.c $(VWS_SRCS) $(WET_SRCS) \
                         $(WUA_SRCS) $(WET)/hosted/vbe_shim.c | build
	$(CC) $(CFLAGS) -I. -I$(WET) -I$(WUA) $^ $(LDLIBS) -o $@

build/test_vws_nest: test_nest.c $(VWS_WUA_SRCS) $(WET_SRCS) \
                    $(WUA_SRCS) $(WET)/hosted/vbe_shim.c | build
	$(CC) $(CFLAGS) -I. -I$(WET) -I$(WUA) $^ $(LDLIBS) -o $@

# The CLI.  Links the pure template library only -- no Wua, no .WET -- so the
# IDE can shell out to it (or link the same file) with nothing else to drag in.
build/vws: vws_cli.c $(VWS_TEMPLATE_SRCS) | build
	$(CC) $(CFLAGS) -I. $^ $(LDLIBS) -o $@


# The run/build half: links the toolkit and Wua, because running a project
# means executing its script and reading the document back.  build/vws stays
# thin (template library only) so the IDE can shell out to it cheaply.
build/vws_run: vws_run.c $(VWS_WUA_SRCS) $(WET_SRCS)                $(WUA_SRCS) $(WET)/hosted/vbe_shim.c | build
	$(CC) $(CFLAGS) -I. -I$(WET) -I$(WUA) $^ $(LDLIBS) -o $@

test: build/test_vws build/test_vws_designer build/test_vws_templates build/vws build/vws_run
	./build/test_vws
	./build/test_vws_designer
	./build/test_vws_templates
	./build/test_vws_nest
	./build/vws --list >/dev/null

clean:
	rm -rf build
