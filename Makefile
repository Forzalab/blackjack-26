main: main.o draw.o
	g++ -g main.o draw.o -o a.out -lbridges -lcurl -pthread

draw.o: draw.h draw.cc
	g++ -Wall -O3 -c draw.cc -o draw.o
	
main.o: main.cc
	g++ -Wall -O3 -pthread -c main.cc -o main.o

clean:
	rm *.o
