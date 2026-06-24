CC = gcc
CFLAGS = -Wall -Werror
PRJ = hook_malloc
OBJS = hook_malloc.o
LIB = lib${PRJ}.so

${LIB} : ${OBJS}
	$(LINK.c) -shared $^ $(LDLIBS) -o $@
