#pragma once
// The other cars and the people on the course, as the learner and the examiner see them. Fleet.h drives them. No engine types.
#include <string>
#include <vector>

namespace sim
{
struct Mover                                    // one of the others as it is seen
{
	int Id = 0; bool Walks = false;
	double X = 0, Y = 0, Yaw = 0, V = 0, L = 4.4, W = 1.695;                  // middle of the body
	int Lamp = 0; bool Brakes = false;          // 1 left, -1 right
	double Rolled = 0, Steer = 0;               // metres, for wheels and legs
	double X1 = 0, Y1 = 0, Yaw1 = 0;            // where it will be in a second
};

struct Guest                                    // one of them for a single exercise: put on this street, driving like the others or standing there; or somebody at this zebra
{
	std::string Street; int Way = 1;            // where; for people the number of the zebra, and from its first end (1) or its last (-1)
	double S = 0, Kmh = 20;                     // the bumper along the street, metres; 0: it stands and stays. People: seconds until they are ready to go
	bool Walks = false;
	double After = 0;                           // a car: nothing before this second
};
struct Learner                                  // the car that is examined, as the others see it
{
	double X = 0, Y = 0, Yaw = 0, V = 0, Steer = 0;                           // middle of the body
	int Lamp = 0, Next = 0;                     // its blinker; the turn it was told to take
	bool Is = true;
};

struct Bother { int Car = 0; enum class Why { Crossing, Behind, Oncoming } Is = Why::Crossing; double Brake = 0; };      // one of the others has to slow down for the learner though it goes first; m/s2 it needs
struct Others                                   // what the examiner sees of them
{
	bool Any = false;
	double Ahead = 1e9, AheadKmh = 0;           // metres of road to the car in front, and its speed
	bool Wait = false;                          // waiting is right now: somebody is in the way or goes first
	bool First = false;                         // in a bend: somebody goes first at the crossing right behind it
	double Beside = 1e9;                        // metres between the bodies of this car and another one next to it
	double Person = 1e9;                        // and to the nearest person
	bool Zebra = false;                         // the bumper is on a zebra that somebody is using right in front of it
	std::vector<Bother> Bothers;
	std::vector<Mover> Near;                    // all of them within 45 m
};
}
