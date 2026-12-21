CC = i686-w64-mingw32-gcc
CXX = i686-w64-mingw32-g++
RC = i686-w64-mingw32-windres
CXXFLAGS ?= -std=c++17 -O2 -msse2 -mfpmath=sse -Wall -Wextra -Wpedantic -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN -D_WIN32_WINNT=0x0501 -DWINVER=0x0501 -DNTDDI_VERSION=0x05010300 -Isrc/third_party/hijri -Ibuild/gen -I$(COMMON_DIR)/src
LDFLAGS ?= -municode -mwindows -static -static-libgcc -static-libstdc++
LDLIBS ?= -lcomctl32 -lcomdlg32 -lshell32 -lole32 -luser32 -lgdi32 -ladvapi32

BUILD ?= build
DIST ?= dist
COMMON_DIR ?= third_party/win32-common
ENGINE_DLL ?= ../salaattime-engine/build/SalaatTime.dll

CORE_SRC := src/util.cpp src/localize.cpp src/settings.cpp \
	src/engine.cpp src/journal.cpp src/cities.cpp src/hijri_ru.cpp
COMMON_SRC := $(COMMON_DIR)/src/json.cpp $(COMMON_DIR)/src/atomic_file.cpp \
	$(COMMON_DIR)/src/text_util.cpp
APP_SRC := src/main.cpp src/mainwindow.cpp src/dialogs.cpp
COMMON_OBJ := $(patsubst $(COMMON_DIR)/src/%.cpp,$(BUILD)/common_%.o,$(COMMON_SRC))
COMMON_TEST_OBJ := $(patsubst $(COMMON_DIR)/src/%.cpp,$(BUILD)/common_%.test.o,$(COMMON_SRC))
CORE_OBJ := $(patsubst src/%.cpp,$(BUILD)/%.o,$(CORE_SRC)) $(BUILD)/hijri.o $(COMMON_OBJ)
APP_OBJ := $(patsubst src/%.cpp,$(BUILD)/%.o,$(APP_SRC))
TEST_OBJ := $(patsubst src/%.cpp,$(BUILD)/%.test.o,$(CORE_SRC)) $(BUILD)/hijri.test.o $(COMMON_TEST_OBJ)

ASSETS := src/assets/app.ico src/assets/SalaatTime.xml
VERSION_ARGS := --name "Salaat Journal" --description "Salaat Journal" --internal SalaatJournal --exe SalaatJournal.exe

.PHONY: all app test-dll dist test test-wine icons clean

all: app

app: $(DIST)/SalaatJournal.exe dist/SalaatTime.dll

icons:
	python3 tools/gen_app_ico.py

$(BUILD)/gen/version.h $(BUILD)/gen/version.rc $(BUILD)/gen/version.iss $(BUILD)/gen/gen_version.manifest &: VERSION tools/gen_version.py src/app.manifest | $(BUILD)
	python3 tools/gen_version.py $(VERSION_ARGS)

$(BUILD)/version.res: $(BUILD)/gen/version.rc | $(BUILD)
	$(RC) -I src -I build/gen -i $< -O coff -o $@

$(BUILD)/%.o: src/%.cpp src/*.h $(BUILD)/gen/version.h | $(BUILD)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD)/%.test.o: src/%.cpp src/*.h $(BUILD)/gen/version.h | $(BUILD)
	$(CXX) $(CXXFLAGS) -DSALAAT_JOURNAL_TEST -c $< -o $@

$(BUILD)/common_%.o: $(COMMON_DIR)/src/%.cpp $(COMMON_DIR)/src/*.h | $(BUILD)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD)/common_%.test.o: $(COMMON_DIR)/src/%.cpp $(COMMON_DIR)/src/*.h | $(BUILD)
	$(CXX) $(CXXFLAGS) -DSALAAT_JOURNAL_TEST -c $< -o $@

$(BUILD)/hijri.o: src/third_party/hijri/hijri.c src/third_party/hijri/hijri.h | $(BUILD)
	$(CC) -O2 -Wall -Isrc/third_party/hijri -c $< -o $@

$(BUILD)/hijri.test.o: src/third_party/hijri/hijri.c src/third_party/hijri/hijri.h | $(BUILD)
	$(CC) -O2 -Wall -Isrc/third_party/hijri -c $< -o $@

$(BUILD)/%.res: src/%.rc src/*.h src/app.manifest $(BUILD)/gen/gen_version.manifest $(ASSETS) | $(BUILD)
	$(RC) -I src -I build/gen -i $< -O coff -o $@

$(BUILD):
	mkdir -p $(BUILD)

$(DIST)/SalaatJournal.exe: $(CORE_OBJ) $(APP_OBJ) $(BUILD)/app.res $(BUILD)/version.res
	mkdir -p $(DIST)
	$(CXX) $(LDFLAGS) -o $@ $(CORE_OBJ) $(APP_OBJ) $(BUILD)/app.res $(BUILD)/version.res $(LDLIBS)

$(DIST)/SalaatTime.dll: $(ENGINE_DLL)
	mkdir -p $(DIST)
	cp $(ENGINE_DLL) $@

dist: app

$(BUILD)/test_journal.exe: tests/test_journal.cpp $(TEST_OBJ) | $(BUILD)
	$(CXX) $(CXXFLAGS) -mconsole -static -static-libgcc -static-libstdc++ -o $@ \
		tests/test_journal.cpp $(TEST_OBJ) \
		-lshell32 -lole32 -luser32 -lgdi32 -ladvapi32

test-dll: $(BUILD)/test_journal.exe
	cp $(ENGINE_DLL) $(BUILD)/SalaatTime.dll
	cp src/assets/SalaatTime.xml $(BUILD)/SalaatTime.xml

test: test-dll
	@echo "Run inside the dev container: wine $(BUILD)/test_journal.exe"

clean:
	rm -rf $(BUILD) $(DIST)
