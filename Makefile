# Pizza compiler build (owner: M1).
#
#   make          build ./pizza
#   make test     build, then run every test suite in tests/
#   make unit     build and run the unit tests in tests/unit/
#   make gui      build, then start the GUI at http://localhost:3000 (needs Node)
#   make clean    remove build/ and ./pizza
#
# Everything generated goes to build/, except ./pizza itself. Each .c file is
# compiled to its own .o, so a change rebuilds only what depends on it.
# A new .c file in one of the SRC_DIRS is picked up automatically.
#
# Tool names can be overridden, e.g. on Windows with WinFlexBison:
#   make FLEX=win_flex BISON=win_bison
# Bison 3.6 or newer is required (parse.error custom).

CC     = gcc
FLEX   = flex
BISON  = bison
# __USE_MINGW_ANSI_STDIO: MinGW printf understands %lld (no effect on Linux).
CFLAGS = -Wall -g -D__USE_MINGW_ANSI_STDIO=1
TARGET = pizza
BUILD  = build

# Any grammar conflict fails the build (project rule: 0 conflicts, no %expect).
BISONFLAGS = -Werror=conflicts-sr -Werror=conflicts-rr

SRC_DIRS = src src/frontend src/semantic src/ir src/common

# Headers are included by name ("diag.h"), so every source folder is on the
# include path; build/ is there for parser.tab.h.
INCLUDES = $(addprefix -I,$(SRC_DIRS)) -I$(BUILD)
# -MMD writes a .d file beside each .o listing the headers it includes.
COMPILE  = $(CC) $(CFLAGS) $(INCLUDES) -MMD -MP

PARSER_C = $(BUILD)/parser.tab.c
PARSER_H = $(BUILD)/parser.tab.h
LEXER_C  = $(BUILD)/lex.yy.c

SOURCES = $(wildcard $(addsuffix /*.c,$(SRC_DIRS)))
OBJECTS = $(SOURCES:%.c=$(BUILD)/%.o) $(BUILD)/parser.tab.o $(BUILD)/lex.yy.o

UNIT_TESTS = test_diag test_symtab test_types test_quad test_calls
UNIT_BINS  = $(addprefix $(BUILD)/tests/unit/,$(UNIT_TESTS))

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) -o $@ $(OBJECTS)

# ---- generated sources ----------------------------------------------------

$(PARSER_C): src/frontend/parser.y
	@mkdir -p $(@D)
	$(BISON) $(BISONFLAGS) -d -o $@ $<

# Written by the same bison run as parser.tab.c.
$(PARSER_H): $(PARSER_C) ;

$(LEXER_C): src/frontend/lexer.l
	@mkdir -p $(@D)
	$(FLEX) -o $@ $<

# ---- objects --------------------------------------------------------------

# parser.tab.h must exist before the first compile; after that the .d files
# say which objects really depend on it.
$(OBJECTS): | $(PARSER_H)

$(BUILD)/%.o: %.c
	@mkdir -p $(@D)
	$(COMPILE) -c -o $@ $<

$(BUILD)/%.o: $(BUILD)/%.c
	$(COMPILE) -c -o $@ $<

# ---- unit tests: each links only the modules it needs ----------

COMMON_OBJS   = $(BUILD)/src/common/diag.o $(BUILD)/src/common/memoryAllocation.o
QUAD_OBJ      = $(BUILD)/src/ir/quad.o
TYPES_OBJ     = $(BUILD)/src/semantic/types.o
SYMTAB_OBJ    = $(BUILD)/src/semantic/symtab.o
CALLS_OBJ     = $(BUILD)/src/semantic/calls.o

$(BUILD)/tests/unit/test_diag:   $(COMMON_OBJS)
$(BUILD)/tests/unit/test_types:  $(TYPES_OBJ) $(COMMON_OBJS)
$(BUILD)/tests/unit/test_quad:   $(QUAD_OBJ) $(COMMON_OBJS)
$(BUILD)/tests/unit/test_symtab: $(SYMTAB_OBJ) $(TYPES_OBJ) $(COMMON_OBJS)
$(BUILD)/tests/unit/test_calls:  $(CALLS_OBJ) $(SYMTAB_OBJ) $(TYPES_OBJ) $(QUAD_OBJ) $(COMMON_OBJS)

$(UNIT_BINS): %: %.o
	$(CC) $(CFLAGS) -o $@ $^

unit: $(UNIT_BINS)
	@for t in $(UNIT_BINS); do echo "== $$t"; ./$$t || exit 1; done

test: $(TARGET) unit
	bash tests/run_tests.sh ./$(TARGET)

gui: $(TARGET)
	node gui/server.js

clean:
	rm -rf $(BUILD)
	rm -f $(TARGET) $(TARGET).exe

-include $(OBJECTS:.o=.d) $(UNIT_BINS:=.d)

.PHONY: all test unit gui clean
.SECONDARY:
