CXX ?= c++
CXXFLAGS ?= -O2 -std=c++17 -Wall -Wextra -Wpedantic
CPPFLAGS = -Icommon -Ilab02_crawler -Ilab04_stemmer -Ilab08_search
MONGO_PACKAGE := $(shell pkg-config --exists mongoc2 && echo mongoc2 || echo libmongoc-1.0)
MONGO_CFLAGS := $(shell pkg-config --cflags $(MONGO_PACKAGE))
MONGO_LIBS := $(shell pkg-config --libs $(MONGO_PACKAGE))
CPPFLAGS += $(MONGO_CFLAGS)
STEM_SIGNATURE := $(shell cat lab04_stemmer/stemmer.cpp lab04_stemmer/english_stem.h lab04_stemmer/porter_rules.h lab04_stemmer/russian_stem.h lab04_stemmer/stem_rules.h | LC_ALL=C shasum -a 256 | cut -c 1-16)
LEMMA_SIGNATURE := $(shell cat lab04_stemmer/lemma.cpp lab04_stemmer/lemma_dictionary.h | LC_ALL=C shasum -a 256 | cut -c 1-16)
CPPFLAGS += -DIR_STEM_SIGNATURE=0x$(STEM_SIGNATURE)ULL -DIR_LEMMA_SIGNATURE=0x$(LEMMA_SIGNATURE)ULL
LIBS = -pthread -lz -lcurl $(MONGO_LIBS)
ifeq ($(shell uname -s),Linux)
LIBS += -lcrypto
endif

SOURCES = main.cpp $(wildcard common/*.cpp lab*/*.cpp)
HEADERS = $(wildcard common/*.h lab*/*.h)

.PHONY: all test test-tokenizer test-stemmer clean
all: build/ir
build/ir: $(SOURCES) $(HEADERS) Makefile
	mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(SOURCES) -o $@ $(LIBS)
test: build/ir
	./lab02_crawler/start_mongodb.sh
	./build/ir selftest
test-tokenizer: build/ir
	./build/ir test-tokenizer
test-stemmer: build/ir
	./build/ir test-stemmer
clean:
	rm -f build/ir

build/import_raw: tools/import_raw.cpp
	mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -Wno-deprecated-declarations $< -o $@ $(LIBS) -lsqlite3

build/extract_text: tools/extract_text.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -I$(shell xcrun --show-sdk-path 2>/dev/null)/usr/include/libxml2 $(shell pkg-config --cflags libxml-2.0) $< -o $@ $(shell pkg-config --libs libxml-2.0)
