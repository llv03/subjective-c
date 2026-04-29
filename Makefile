CC = clang
CFLAGS = -std=c11 -Wall -Wextra -O2

SRC = src/main.c src/common.c src/lexer.c src/parser.c src/codegen.c
BIN = subjectivec

.PHONY: all clean demo install

all: $(BIN)

$(BIN): $(SRC)
	$(CC) $(CFLAGS) -o $(BIN) $(SRC)

clean:
	rm -f $(BIN) out.c out demo_out examples/demo_gen.c

demo: $(BIN)
	./$(BIN) compile examples/demo.sc examples/demo_gen.c
	$(CC) -std=c11 -O2 examples/demo_gen.c -lm -o demo_out
	./demo_out

install: $(BIN)
	cp $(BIN) /usr/local/bin/subjectivec
