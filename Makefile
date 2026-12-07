# iui (C++20). `make test` builds every layer against ONLY the headers it may see, then runs all suites.
#   core   -> include/iui/core
#   media  -> core + media
#   win32  -> core + platform/win32   (the pure part; the HWND host is a Windows-only target, see docs/PORTING.md)
# A layer that includes a header from a layer it must not use simply fails to compile.
CXX      ?= g++
CXXFLAGS ?= -std=c++20 -O2 -Wall -Wextra -pthread
B        := build

# sources are found recursively: every module is its own folder (see docs/PORTING_CHECKLIST.md)
CORE_SRC       := $(shell find src/core -name '*.cpp' | sort)
MEDIA_SRC      := $(shell find src/media -name '*.cpp' | sort)
PUBLISHING_SRC := $(shell find src/publishing -name '*.cpp' | sort)
WIN_SRC        := $(shell find src/platform/win32 -maxdepth 1 -name '*.cpp' | sort)

.PHONY: all test check clean layers hostcheck
all: $(B)/libiui_core.a $(B)/libiui_media.a $(B)/libiui_publishing.a $(B)/libiui_platform_win32.a

# ---- restricted include trees (symlinks, so the compiler sees only what a layer may use)
layers:
	@mkdir -p $(B)/layer/core/iui $(B)/layer/media/iui $(B)/layer/publishing/iui $(B)/layer/win32/iui/platform
	@ln -sfn $(abspath include/iui/core)           $(B)/layer/core/iui/core
	@ln -sfn $(abspath include/iui/core)           $(B)/layer/media/iui/core
	@ln -sfn $(abspath include/iui/media)          $(B)/layer/media/iui/media
	@ln -sfn $(abspath include/iui/core)           $(B)/layer/publishing/iui/core
	@ln -sfn $(abspath include/iui/publishing)     $(B)/layer/publishing/iui/publishing
	@ln -sfn $(abspath include/iui/core)           $(B)/layer/win32/iui/core
	@ln -sfn $(abspath include/iui/platform/win32) $(B)/layer/win32/iui/platform/win32

$(B)/core/%.o: src/core/%.cpp | layers
	@mkdir -p $(dir $@); $(CXX) $(CXXFLAGS) -I$(B)/layer/core -c $< -o $@
$(B)/media/%.o: src/media/%.cpp | layers
	@mkdir -p $(dir $@); $(CXX) $(CXXFLAGS) -I$(B)/layer/media -c $< -o $@
$(B)/publishing/%.o: src/publishing/%.cpp | layers
	@mkdir -p $(dir $@); $(CXX) $(CXXFLAGS) -I$(B)/layer/publishing -c $< -o $@
$(B)/win32/%.o: src/platform/win32/%.cpp | layers
	@mkdir -p $(dir $@); $(CXX) $(CXXFLAGS) -I$(B)/layer/win32 -c $< -o $@

$(B)/libiui_core.a: $(patsubst src/core/%.cpp,$(B)/core/%.o,$(CORE_SRC))
	@ar rcs $@ $^
$(B)/libiui_media.a: $(patsubst src/media/%.cpp,$(B)/media/%.o,$(MEDIA_SRC))
	@ar rcs $@ $^
$(B)/libiui_publishing.a: $(patsubst src/publishing/%.cpp,$(B)/publishing/%.o,$(PUBLISHING_SRC))
	@ar rcs $@ $^
$(B)/libiui_platform_win32.a: $(patsubst src/platform/win32/%.cpp,$(B)/win32/%.o,$(WIN_SRC))
	@ar rcs $@ $^

# ---- tests (each links only the layers it covers)
$(B)/core_tests: tests/core/core_tests.cpp $(B)/libiui_core.a
	@$(CXX) $(CXXFLAGS) -I$(B)/layer/core -Itests $< $(B)/libiui_core.a -o $@
$(B)/core_modules_tests: tests/core/core_modules_tests.cpp $(B)/libiui_core.a
	@$(CXX) $(CXXFLAGS) -I$(B)/layer/core -Itests $< $(B)/libiui_core.a -o $@
$(B)/controls_tests: tests/core/controls_tests.cpp $(B)/libiui_core.a
	@$(CXX) $(CXXFLAGS) -I$(B)/layer/core -Itests $< $(B)/libiui_core.a -o $@
$(B)/media_tests: tests/media/media_tests.cpp $(B)/libiui_media.a $(B)/libiui_core.a
	@$(CXX) $(CXXFLAGS) -I$(B)/layer/media -Itests $< $(B)/libiui_media.a $(B)/libiui_core.a -o $@
$(B)/publishing_tests: tests/publishing/publishing_tests.cpp $(B)/libiui_publishing.a $(B)/libiui_core.a
	@$(CXX) $(CXXFLAGS) -I$(B)/layer/publishing -Itests $< $(B)/libiui_publishing.a $(B)/libiui_core.a -o $@
$(B)/win32_tests: tests/platform/win32_tests.cpp $(B)/libiui_platform_win32.a $(B)/libiui_core.a
	@$(CXX) $(CXXFLAGS) -I$(B)/layer/win32 -Itests $< $(B)/libiui_platform_win32.a $(B)/libiui_core.a -o $@

# Type-checks the Windows-only host against tools/winshim/windows.h (declarations only). This validates the host's internal
# consistency on any OS; it does NOT replace building it with MSVC/clang-cl against the real Windows SDK.
hostcheck: layers
	@for f in src/platform/win32/host/*.cpp examples/hello_win32.cpp; do \
	  $(CXX) -std=c++20 -fsyntax-only -Wall -Wextra -DIUI_WIN32_HOST -Itools/winshim -Iinclude -Isrc/platform/win32/host $$f || exit 1; done
	@echo "hostcheck: Windows host type-checks against the shim"

test: check hostcheck $(B)/core_tests $(B)/core_modules_tests $(B)/controls_tests $(B)/media_tests $(B)/publishing_tests $(B)/win32_tests
	@$(B)/core_tests && $(B)/core_modules_tests && $(B)/controls_tests && $(B)/media_tests && $(B)/publishing_tests && $(B)/win32_tests

check:
	@python3 tools/check_layers.py

clean:
	rm -rf $(B)
