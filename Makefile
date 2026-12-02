main: main.o draw.o strategy.o
	g++ -g main.o draw.o strategy.o -o a.out -lbridges -lcurl

draw.o: draw.h draw.cc
	g++ -Wall -O3 -c draw.cc -o draw.o
	
strategy.o: strategy.h strategy.cc
	g++ -Wall -O3 -c strategy.cc -o strategy.o

main.o: main.cc
	g++ -Wall -O3 -c main.cc -o main.o

clean:
	rm *.o
