CXX ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wpedantic -O2 -pthread -Iinclude
TARGET = disk_analyzer

SRCDIR = src
INCDIR = include
OBJDIR = obj

SOURCES = $(wildcard $(SRCDIR)/*.cpp)
OBJECTS = $(patsubst $(SRCDIR)/%.cpp, $(OBJDIR)/%.o, $(SOURCES))

ifeq ($(OS),Windows_NT)
    MKDIR = if not exist $(OBJDIR) mkdir $(OBJDIR)
    RM = rm -rf
else
    MKDIR = mkdir -p $(OBJDIR)
    RM = rm -rf
endif

.PHONY: all clean run test cli help

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(CXXFLAGS) -o $@ $^

$(OBJDIR)/%.o: $(SRCDIR)/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(OBJDIR):
	$(MKDIR)

clean:
	$(RM) $(OBJDIR) $(TARGET) $(TARGET).exe scan_output.json

run: $(TARGET)
	./$(TARGET)

cli: $(TARGET)
	./$(TARGET) --cli .

test: $(TARGET)
	@echo "Running verification test on current directory in CLI mode..."
	./$(TARGET) --cli --apparent -e scan_output.json .
	@echo "Verification completed successfully."

help:
	@echo "Available Makefile targets:"
	@echo "  make        - Build the disk_analyzer executable"
	@echo "  make run    - Build and launch interactive TUI"
	@echo "  make cli    - Build and run non-interactive CLI summary"
	@echo "  make test   - Run automated verification test"
	@echo "  make clean  - Remove object files and binaries"
