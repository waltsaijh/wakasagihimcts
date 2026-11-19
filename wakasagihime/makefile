# makefile
# --------
# You may add your own flags that enable or disable select features in your agent.

include sources.mk

# +-- Set to 0 for English board output --+
CHINESE = 1

CC = g++
LIB_SRC = lib/marisa.cpp lib/cdc.cpp lib/chess.cpp lib/movegen.cpp lib/helper.cpp
SOURCES = wakasagihime.cpp $(LIB_SRC) $(ADD_SOURCES)
REFEREE_DIR = ../showdown_script/referee_program

# normal wakasagi
all:
	g++ -o wakasagi -O2 -DCHINESE_ENABLED=$(CHINESE) -march=native $(SOURCES)

# debug wakasagi
dbg:
	g++ -o wakasagi -g -DCHINESE_ENABLED=$(CHINESE) -march=native $(SOURCES)

# address sanitized wakasagi
why_segfault:
	g++ -o wakasagi -DCHINESE_ENABLED=$(CHINESE) -march=native $(SOURCES) -fsanitize=address,undefined

referee:
	g++ -o $(REFEREE_DIR)/referee -O2 -DCHINESE_ENABLED=$(CHINESE) -march=native $(LIB_SRC) $(REFEREE_DIR)/wakasagihime.cpp

gen:
	g++ -o board_generator/gen board_generator/generator.cpp