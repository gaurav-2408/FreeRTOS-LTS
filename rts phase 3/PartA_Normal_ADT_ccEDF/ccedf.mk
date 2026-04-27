CC = gcc
CFLAGS = -Wall -Wextra -std=c99

ifeq ($(OS),Windows_NT)
EXE = .exe
CLEAN_CMD = powershell -NoProfile -Command "Remove-Item -Force -ErrorAction SilentlyContinue '*.o','ccedf_adt','ccedf_adt.exe','ccedf_report.txt','ccedf_report_check.txt'; exit 0"
else
EXE =
CLEAN_CMD = rm -f *.o ccedf_adt ccedf_adt.exe ccedf_report.txt ccedf_report_check.txt
endif

OBJ = main.o ccedf_adt.o
TARGET = ccedf_adt$(EXE)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJ)

main.o: main.c ccedf_adt.h
	$(CC) $(CFLAGS) -c main.c

ccedf_adt.o: ccedf_adt.c ccedf_adt.h
	$(CC) $(CFLAGS) -c ccedf_adt.c

run: $(TARGET)
	./$(TARGET) input.txt actual.txt ccedf_report.txt 16

clean:
	-$(CLEAN_CMD)
