
CC = gcc
CFLAGS = -g -Wall -Wextra -pedantic -ansi

HEADERS = utils.h tester.h

EXE = tester

OBJ = tester.o utils.o checkUtils.o checkCreateTable.o \
      checkReplaceExtensionByIdx.o checkCreateIndex.o \
      checkPrint.o checkFindKey.o checkAddIndexEntry.o \
      checkAddTableEntry.o
all: $(EXE)

utils.o: utilstemplate.c $(HEADERS)
	@echo Compiling $<...
	$(CC) $(CFLAGS) -c -o $@ $<

%.o: %.c $(HEADERS)
	@echo Compiling $<...
	$(CC) $(CFLAGS) -c -o $@ $<

$(EXE): $(OBJ)
	$(CC) -o $(EXE) $(OBJ)

clean:
	rm -f *.o core $(EXE)
