MOD     := Bass
WIN_CXX := i686-w64-mingw32-g++
WIN_SRC := $(wildcard src/windows/*.cpp)
BASE    := -Os -fno-builtin -fno-exceptions -fno-rtti -fno-ident -ffile-prefix-map="$(CURDIR)"=. -fdebug-prefix-map="$(CURDIR)"=. -s
WIN_FLG := $(BASE) -nostdlib -nodefaultlibs -shared -e _DllMain@12 -Wl,--no-insert-timestamp
WIN_LIB := -lkernel32

.PHONY: win clean

win:
	mkdir -p release
	$(WIN_CXX) $(WIN_FLG) $(WIN_SRC) $(WIN_LIB) -o release/$(MOD).asi

clean:
	rm -f release/*.asi
