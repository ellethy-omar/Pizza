# Pizza compiler build (owner: M1). Order matters: bison writes parser.tab.h,
# which lexer.l and tokens.c include.
#
#   make          build ./pizza
#   make test     build, then run every test suite in tests/
#   make unit     build and run the unit tests in tests/unit/
#   make clean    remove generated files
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

# Any grammar conflict fails the build (project rule: 0 conflicts, no %expect).
BISONFLAGS = -Werror=conflicts-sr -Werror=conflicts-rr

# Hand-written modules.
MODULES = main.c symtab.c types.c quad.c diag.c tokens.c calls.c classes.c vars.c memoryAllocation.c
HEADERS = symtab.h types.h quad.h diag.h tokens.h calls.h classes.h vars.h memoryAllocation.h

GENERATED = parser.tab.c parser.tab.h parser.output lex.yy.c
UNIT_BINS = tests/unit/test_diag tests/unit/test_symtab tests/unit/test_types tests/unit/test_quad tests/unit/test_calls

all: $(TARGET)

parser.tab.c: parser.y
	$(BISON) $(BISONFLAGS) -d -o parser.tab.c parser.y

parser.tab.h: parser.tab.c

lex.yy.c: lexer.l parser.tab.h
	$(FLEX) -o lex.yy.c lexer.l

$(TARGET): parser.tab.c parser.tab.h lex.yy.c $(MODULES) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ parser.tab.c lex.yy.c $(MODULES)

tests/unit/test_diag: tests/unit/test_diag.c diag.c diag.h memoryAllocation.c memoryAllocation.h
	$(CC) $(CFLAGS) -I. -o $@ tests/unit/test_diag.c diag.c memoryAllocation.c

tests/unit/test_symtab: tests/unit/test_symtab.c symtab.c symtab.h types.c types.h diag.c diag.h memoryAllocation.c memoryAllocation.h
	$(CC) $(CFLAGS) -I. -o $@ tests/unit/test_symtab.c symtab.c types.c diag.c memoryAllocation.c

tests/unit/test_types: tests/unit/test_types.c types.c types.h memoryAllocation.c memoryAllocation.h
	$(CC) $(CFLAGS) -I. -o $@ tests/unit/test_types.c types.c memoryAllocation.c

tests/unit/test_quad: tests/unit/test_quad.c quad.c quad.h memoryAllocation.c memoryAllocation.h
	$(CC) $(CFLAGS) -I. -o $@ tests/unit/test_quad.c quad.c memoryAllocation.c

tests/unit/test_calls: tests/unit/test_calls.c calls.c calls.h diag.c diag.h quad.c quad.h symtab.c symtab.h types.c types.h memoryAllocation.c memoryAllocation.h
	$(CC) $(CFLAGS) -I. -o $@ tests/unit/test_calls.c calls.c diag.c quad.c symtab.c types.c memoryAllocation.c

unit: $(UNIT_BINS)
	@for t in $(UNIT_BINS); do echo "== $$t"; ./$$t || exit 1; done

test: $(TARGET) unit
	bash tests/run_tests.sh ./$(TARGET)

clean:
	rm -f $(GENERATED) $(TARGET) $(TARGET).exe $(UNIT_BINS) $(addsuffix .exe,$(UNIT_BINS))

.PHONY: all test unit clean
