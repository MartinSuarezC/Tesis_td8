#include <iostream>
#include <fstream>
#include <cstdlib>
#include <random>


// g++ generator.cpp -o generator
// ./generator 5 20 15 5 123 5 24
// amarras, barcos, mareas, factor, seed, duración mínima y máxima de barco
using namespace std;

int main(int argc, char* argv[])
{
	if( argc != 6 && argc != 8 )
	{
		cout << "Usage: (berths) (ships) (tides) (factor) (seed) [ship_min ship_max]" << endl;
		return 1;
	}

	int berths = atoi(argv[1]);
	int ships = atoi(argv[2]);
	int tides = atoi(argv[3]);
	float factor = atof(argv[4]);
	int seed = atoi(argv[5]);
	int ship_min = argc == 8 ? atoi(argv[6]) : 5;
	int ship_max = argc == 8 ? atoi(argv[7]) : 24;
	if (ship_min <= 0 || ship_max < ship_min)
	{
		cout << "Invalid ship duration range" << endl;
		return 1;
	}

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
	mt19937 ship_rng(seed);
	uniform_int_distribution<int> ship_duration(ship_min, ship_max);
	for(int i=0; i<ships; ++i)
	{
		int length = ship_duration(ship_rng);
		fs << (i+1) << "\t" << length << endl;
	}

	ft.close();
	fs.close();
	
	return 0;
}
