#include <iostream>
#include <fstream>
#include <cstdlib>
#include <random>


// g++ generator.cpp -o generator
// ./generator 5 20 15 5 123 5 24
// ./generator 5 20 15 5 123 5 24 10 12
// amarras, barcos, mareas, factor, seed, duración mínima y máxima de barco,
// período mínimo y máximo entre mareas (en horas, de inicio a inicio)
//
// Sin los dos últimos valores las mareas se separan como siempre: un hueco al
// azar de 0 a 9.9 h entre el fin de una y el inicio de la siguiente. Con ellos,
// cada marea empieza entre tide_min y tide_max horas después de la anterior.
using namespace std;

int main(int argc, char* argv[])
{
	if( argc != 6 && argc != 8 && argc != 10 )
	{
		cout << "Usage: (berths) (ships) (tides) (factor) (seed) [ship_min ship_max [tide_min tide_max]]" << endl;
		return 1;
	}

	int berths = atoi(argv[1]);
	int ships = atoi(argv[2]);
	int tides = atoi(argv[3]);
	float factor = atof(argv[4]);
	int seed = atoi(argv[5]);
	int ship_min = argc >= 8 ? atoi(argv[6]) : 5;
	int ship_max = argc >= 8 ? atoi(argv[7]) : 24;
	if (ship_min <= 0 || ship_max < ship_min)
	{
		cout << "Invalid ship duration range" << endl;
		return 1;
	}

	// Período entre mareas, de inicio a inicio. Sin estos dos valores se usa
	// el hueco de siempre y la instancia sale igual que antes.
	bool fixed_period = argc == 10;
	float tide_min = fixed_period ? atof(argv[8]) : 0;
	float tide_max = fixed_period ? atof(argv[9]) : 0;
	if (fixed_period && (tide_min <= 0 || tide_max < tide_min))
	{
		cout << "Invalid tide period range" << endl;
		return 1;
	}

	cout << "Berths: " << berths << endl;
	cout << "Ships: " << ships << endl;
	cout << "Tides: " << tides << endl;
	cout << "Factor: " << factor << endl;
	if (fixed_period)
	{
		cout << "Tide period: " << tide_min << " to " << tide_max << endl;
	}

	ofstream fs("ships.dat");
	ofstream ft("tides.dat");
	srand(seed);

	float current = 0;      // fin de la marea anterior (modo de siempre)
	float start = 0;        // inicio de la marea anterior (modo con período)
	float last_length = 0;  // largo de la marea anterior (modo con período)

	for(int i=0; i<tides; ++i)
	{
		float tide_start;

		if (!fixed_period)
		{
			// Hueco al azar entre el fin de una marea y el inicio de la
			// siguiente: exactamente lo de antes.
			current += (rand() % 100) / 10.0;
			tide_start = current;
		}
		else
		{
			// Período de inicio a inicio, entre tide_min y tide_max.
			float period = tide_min
			             + (tide_max - tide_min) * ((rand() % 101) / 100.0);

			// Si la marea anterior dura más que el período, las dos se
			// pisarían: se espera a que termine.
			if (i > 0 && period < last_length)
			{
				period = last_length;
			}

			start += period;
			tide_start = start;
		}

		float length = factor * ((rand() % 100) / 100.0);

		ft << (i+1) << "\t" << tide_start << "\t" << (tide_start+length) << endl;

		current += length;
		last_length = length;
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
