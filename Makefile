CC=gcc
CFLAGS=-Wall
LIBFLAGS=-lssl -lcrypto

MAIN=main
EXEC=pignoufs.exe
TEST=test.exe
CINTA=cinta.exe
UTILITARY=utilitary.exe

OBJDIR=obj

SRCDIR=src
SRCOBJDIR=$(OBJDIR)/$(SRCDIR)
SRCOBJSTRUCTURESDIR=$(SRCOBJDIR)/structures
SRCOBJCONTAINERSDIR=$(SRCOBJDIR)/container
SRCOBJCOMMANDDIR=$(SRCOBJDIR)/command
SRCOBJRUNDIR=$(SRCOBJDIR)/run
SRCOBJUTILSDIR=$(SRCOBJDIR)/utils

TESTDIR=tests
TESTOBJDIR=$(OBJDIR)/$(TESTDIR)

UTILITARIESDIR=utilitaries
UTILITARIESOBJDIR=$(OBJDIR)/$(UTILITARIESDIR)

CINTADIR=cinta
CINTAOBJDIR=$(OBJDIR)/$(CINTADIR)

VALGRIND=valgrind
VALGRIND_OPTS=--leak-check=full --show-leak-kinds=all --errors-for-leak-kinds=all --error-exitcode=1 -s

SRCFILES := $(shell find $(SRCDIR) -type f -name "*.c")
SRCHFILES := $(shell find $(SRCDIR) -type f -name "*.h")

TESTCFILES := $(shell find $(TESTDIR) -type f -name "*.c")
TESTHFILES := $(shell find $(TESTDIR) -type f -name "*.h")
CINTAFILES := $(shell find $(CINTADIR) -type f -name "*.c")
UTILITARIESFILES := $(shell find $(UTILITARIESDIR) -type f -name "*.c")

ALLFILES := $(SRCFILES) $(SRCHFILES) $(TESTCFILES) $(TESTHFILES) $(UTILITARIESFILES)

OBJFILES := $(patsubst $(SRCDIR)/%.c, $(SRCOBJDIR)/%.o, $(SRCFILES))
TESTOBJFILES := $(patsubst $(TESTDIR)/%.c,$(TESTOBJDIR)/%.o,$(TESTCFILES))
CINTAOBJFILES := $(patsubst $(CINTADIR)/%.c,$(CINTAOBJDIR)/%.o,$(CINTAFILES))
UTILITARIESOBJFILES := $(patsubst $(UTILITARIESDIR)/%.c,$(UTILITARIESOBJDIR)/%.o,$(UTILITARIESFILES))

$(shell mkdir -p $(SRCOBJDIR))
$(shell mkdir -p $(TESTOBJDIR))
$(shell mkdir -p $(CINTAOBJDIR))
$(shell mkdir -p $(UTILITARIESOBJDIR))

$(shell mkdir -p $(SRCOBJSTRUCTURESDIR))
$(shell mkdir -p $(SRCOBJCONTAINERSDIR))
$(shell mkdir -p $(SRCOBJCOMMANDDIR))
$(shell mkdir -p $(SRCOBJRUNDIR))
$(shell mkdir -p $(SRCOBJUTILSDIR))


$(SRCOBJDIR)/%.o: $(SRCDIR)/%.c
	$(CC) -c -MMD -MP -o  $@ $< $(CFLAGS)

$(TESTOBJDIR)/%.o: $(TESTDIR)/%.c
	$(CC) -c -o $@ $< $(CFLAGS)

$(CINTAOBJDIR)/%.o: $(CINTADIR)/%.c $(CINTADIR)/%.h
	$(CC) -c -o $@ $< $(CFLAGS)

$(UTILITARIESOBJDIR)/%.o: $(UTILITARIESDIR)/%.c
	$(CC) -c -o $@ $< $(CFLAGS)

.PHONY: all

all : $(OBJFILES)
	$(CC) $(CFLAGS) -o $(EXEC) $(OBJFILES) $(LIBFLAGS)

.PHONY: format fmt check-format

format fmt:
	clang-format -i $(ALLFILES)

check-format:
	clang-format --dry-run --Werror $(ALLFILES)

.PHONY: exec-valgrind

exec-valgrind: all
	$(VALGRIND) $(VALGRIND_OPTS) ./$(EXEC)

.PHONY: compile-utilitaries

compile-utilitaries: $(UTILITARIESOBJFILES)
	$(CC) -o $(UTILITARY) $^ $(CFLAGS) $(LIBFLAGS)

.PHONY: exec-utilitaries

exec-utilitaries: compile-utilitaries
	./$(UTILITARY) $(ARG)

test: compile-tests
	./$(TEST)

.PHONY: test-valgrind

test-valgrind: compile-tests-valgrind 
	$(VALGRIND) $(VALGRIND_OPTS) ./$(TEST)

.PHONY: compile-tests compile-tests-valgrind

compile-tests-valgrind: $(filter-out $(SRCOBJDIR)/$(MAIN).o, $(OBJFILES)) $(TESTOBJFILES) $(CINTAOBJFILES)
	$(CC) -o $(TEST) $^ -g $(CFLAGS) $(LIBFLAGS)

compile-tests: $(filter-out $(SRCOBJDIR)/$(MAIN).o, $(OBJFILES)) $(TESTOBJFILES) $(CINTAOBJFILES)
	$(CC) -o $(TEST) $^ $(CFLAGS) $(LIBFLAGS)

.PHONY: clean

clean :
	rm -rf $(OBJDIR) $(EXEC) $(TEST) $(CINTA) $(UTILITARY)
