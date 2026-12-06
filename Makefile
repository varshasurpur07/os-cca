CXX ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wpedantic -O2 -pthread -Iinclude
LDFLAGS ?= -pthread
TARGET = disk_analyzer

SRCDIR = src
INCDIR = include
OBJDIR = obj

SOURCES = $(wildcard $(SRCDIR)/*.cpp)
OBJECTS = $(patsubst $(SRCDIR)/%.cpp, $(OBJDIR)/%.o, $(SOURCES))

.PHONY: all clean run test cli help

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

$(OBJDIR)/%.o: $(SRCDIR)/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(OBJDIR):
	mkdir -p $(OBJDIR)

clean:
	rm -rf $(OBJDIR) $(TARGET) scan_data.json scan_output.json

run: $(TARGET)
	./$(TARGET)

cli: $(TARGET)
	./$(TARGET) --cli .

test: $(TARGET)
	@echo "Running verification test on current directory in CLI mode..."
	./$(TARGET) --cli --apparent -e scan_data.json .
	@echo "Verification completed successfully."

help:
	@echo "Available Makefile targets:"
	@echo "  make        - Build the disk_analyzer executable"
	@echo "  make run    - Build and launch interactive TUI"
	@echo "  make cli    - Build and run non-interactive CLI summary"
	@echo "  make test   - Build and test CLI + JSON export"
	@echo "  make clean  - Remove build artifacts and generated JSON"
