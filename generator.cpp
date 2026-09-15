#include <iostream>
#include <fstream>
#include <cstdlib>


// g++ generator.cpp -o generator
// ./generator 5 20 15 5 123
// cantidad de amarras, cantidad de barcos, cantidad de mareas, factor que determina la duración de las mareas, seed aleatoria
using namespace std;

int main(int argc, char* argv[])
{
	if( argc < 6 )
	{
		cout << "Usage: (berths) (ships) (tides) (factor) (seed)" << endl;
		return 1;
	}

	int berths = atoi(argv[1]);
	int ships = atoi(argv[2]);
	int tides = atoi(argv[3]);
	float factor = atof(argv[4]);
	int seed = atoi(argv[5]);

	cout << "Berths: " << berths << endl;
	cout << "Ships: " << ships << endl;
	cout << "Tides: " << tides << endl;
	cout << "Factor: " << factor << endl;

	ofstream fs("ships.dat");
	ofstream ft("tides.dat");
	srand(seed);

	float current = 0;
	for(int i=0; i<tides; ++i)
	{
		current += (rand() % 100) / 10.0;
		float length = factor * ((rand() % 100) / 100.0);

		ft << (i+1) << "\t" << current << "\t" << (current+length) << endl;
		current += length;
	}

	fs << berths << endl;
	for(int i=0; i<ships; ++i)
	{
		int length = 5 + rand() % 20;
		fs << (i+1) << "\t" << length << endl;
	}

	ft.close();
	fs.close();
	
	return 0;
}
