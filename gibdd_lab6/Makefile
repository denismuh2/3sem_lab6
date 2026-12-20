PG_CONFIG ?= pg_config
CXX ?= g++

CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -Iinclude -I"$(shell $(PG_CONFIG) --includedir)"
LDFLAGS = -L"$(shell $(PG_CONFIG) --libdir)" -lpq
PSQL = "$(shell $(PG_CONFIG) --bindir)/psql" -X -v ON_ERROR_STOP=1
SRC = app/main.cpp src/database.cpp src/queries.cpp src/actions.cpp

all: gibdd

gibdd: $(SRC) $(wildcard include/*.h)
	$(CXX) $(CXXFLAGS) $(SRC) -o gibdd $(LDFLAGS)

setup:
	$(PSQL) -d postgres -f sql/setup.sql

run: gibdd
	./gibdd

check:
	$(PSQL) -d laba6_gibdd -f tests/check.sql

clean:
	rm -f gibdd

.PHONY: all setup run check clean
