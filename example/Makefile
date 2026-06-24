CC = gcc
CFLAGS = -I./include -Wall -Wextra -Werror -g
PRJ = my_secmalloc
OBJS = src/my_secmalloc.o
SLIB = lib${PRJ}.a
LIB = lib${PRJ}.so

all: ${LIB}

${LIB} : CFLAGS += -fpic -shared
${LIB} : ${OBJS}

${SLIB}: ${OBJS}

dynamic: CFLAGS += -DDYNAMIC
dynamic: clean ${OBJS} ${LIB}

static: ${SLIB}

clean:
	${RM} src/.*.swp src/*~ src/*.o test/*.o

distclean: clean
	${RM} ${SLIB} ${LIB}

build_test: CFLAGS += -DTEST -fsanitize=address
build_test: ${OBJS} test/test.o
	$(CC) -o test/test $^ -lasan -lcriterion -Llib

test: build_test
	LD_LIBRARY_PATH=./lib test/test -j1 --verbose=0


.PHONY: all clean build_test dynamic test static distclean

%.so:
	$(LINK.c) -shared $^ $(LDLIBS) -o $@

%.a:
	${AR} ${ARFLAGS} $@ $^
