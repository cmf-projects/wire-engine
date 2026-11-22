# Local workflow.
#
#   make build    configure + compile, and link compile_commands.json for clangd
#   make clean

BUILD_DIR ?= build

.PHONY: all build clean

all: build

build:
	cmake -S . -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
	cmake --build $(BUILD_DIR)
	@# clangd looks for compile_commands.json in the source root, not in build/
	@if [ -f $(BUILD_DIR)/compile_commands.json ] && [ ! -e compile_commands.json ]; then \
		ln -sf $(BUILD_DIR)/compile_commands.json compile_commands.json; \
	fi

clean:
	rm -rf $(BUILD_DIR)
