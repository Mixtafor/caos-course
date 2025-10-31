COMPILER=arm-linux-gnueabihf-gcc
CXXCOMPILER=arm-linux-gnueabihf-g++
QEMU=qemu-arm
SYSROOT=/usr/arm-linux-gnueabihf/libc/
GDB_PORT=4321
# семь бед - один ответ...
C_OR_CXX=$$(ls *.cpp 1>/dev/null 2>&1 && echo ${CXXCOMPILER} || echo ${COMPILER})

all: test_simple

# чтоб проше тестить
run: FLAGS=-ggdb
run: eval-expression
	$(QEMU) -L $(SYSROOT) eval-expression '$(EXPRESSION)'

run-gdb: FLAGS=-ggdb
run-gdb: eval-expression
	$(QEMU) -L $(SYSROOT) -g $(GDB_PORT) eval-expression "$(EXPRESSION)"

eval-expression: eval-expression.o compiler.o
	$(COMPILER) $(FLAGS) eval-expression.o compiler.o -o eval-expression

# а тут тесты
test_simple: test
	$(QEMU) -L $(SYSROOT) test

test: test_simple.o compiler.o
	$(C_OR_CXX) test_simple.o compiler.o -o test

%.o: %.c
	$(COMPILER) $(FLAGS) -c $< -o $@

%.o: %.cpp
	$(CXXCOMPILER) $(FLAGS) -c $< -o $@

clean:
	rm *.o test eval-expression

.PHONY: all run run-gdb clean

