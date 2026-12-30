CXX ?= c++
PYTHON ?= python3
DROPKICK ?= dropkick
VICE ?= x64sc
PICTURES = prism iris-dusk swallowtail dichroic
SOURCES = $(foreach name,$(PICTURES),examples/sources/$(name).png)
.PHONY: fit viewer standalone unit examples black grey black-7plus1 test
fit: build/bin/fit

build/bin/fit: native/fit.cpp native/loud.hpp native/schedule.hpp native/surround.hpp
	mkdir -p build/bin
	$(CXX) -O3 -std=c++17 -Wall -Wextra $< -o $@

standalone:
	$(PYTHON) tools/standalone.py

viewer:
	$(PYTHON) viewer/build.py "$(DROPKICK)"

black: fit
	$(PYTHON) ixfli200 --preset all --surround black $(SOURCES)

grey: fit
	$(PYTHON) ixfli200 --preset all --surround grey --output-dir build/grey $(SOURCES)

black-7plus1: fit
	$(PYTHON) ixfli200 --preset all --surround black-7plus1 --output-dir build/black-7plus1 $(SOURCES)

examples: black grey black-7plus1
	$(PYTHON) tools/compare.py

unit:
	PYTHONPATH=src $(PYTHON) -m unittest discover -s tests -v

test: unit examples
	PYTHONPATH=src $(PYTHON) tests/check_pattern.py
	$(PYTHON) tests/check_vice.py --vice "$(VICE)" build/pattern/quiet build/pattern/loud \
		$(foreach root,build build/grey build/black-7plus1,$(foreach name,$(PICTURES),$(root)/$(name)/quiet $(root)/$(name)/loud))
