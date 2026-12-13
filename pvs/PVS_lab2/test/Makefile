# Нативная сборка логических модулей с заглушками вместо HAL.
# Запуск: make -C test run

CC      := clang
CFLAGS  := -std=gnu11 -Wall -Wextra -g -Ifake -I../Core/Inc
SOURCES := test_main.c stubs.c ../Core/Src/ring_buf.c ../Core/Src/console.c ../Core/Src/traffic_light.c
TARGET  := tests

$(TARGET): $(SOURCES)
	$(CC) $(CFLAGS) -o $@ $(SOURCES)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET)
	rm -rf $(TARGET).dSYM

.PHONY: run clean
