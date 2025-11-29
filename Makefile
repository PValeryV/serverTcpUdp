CXX=g++
CXXFLAGS= -std=c++17 -Wall -Wextra -O2


all:
	mkdir -p bin
	mkdir -p obj
	$(CXX) $(CXXFLAGS)  -c src/server.cpp -o obj/server.o	
	$(CXX) $(CXXFLAGS)  -c src/main.cpp -o obj/main.o
	$(CXX) $(CXXFLAGS)  -o bin/app ./obj/server.o ./obj/main.o

clean:
	rm -rf obj/*
	rm -rf bin/*

run:
	cd ./bin; ./app;
