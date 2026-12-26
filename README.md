# Multithreaded Ghost Hunt Simulation

## Project Overview
A C-based ghost hunt simulation developed on Linux for COMP 2401 at Carleton University. The application simulates hunters exploring a building, collecting evidence, and managing shared resources through sequential and multithreaded execution.

## Features
- Sequential and multithreaded simulation modes
- Binary file parsing
- Dynamic memory allocation
- Linked list data structures
- Thread synchronization using mutexes
- Real-time simulation event logging
- Automated testing

## My Contributions
- Implemented binary building and crew file loading.
- Established room connections using pointers.
- Implemented dynamic memory allocation and resource cleanup.
- Collaborated on multithreaded execution and synchronization.
- Conducted automated building tests and memory analysis using Valgrind.

## Technologies Used
- C
- Linux
- POSIX Threads (pthreads)
- GCC
- Make
- Valgrind

## Build and Run

Compile the application:

    make

Run in sequential mode:

    ./hunt data/tanglewood.bldg data/society.crew

Run in multithreaded mode:

    ./hunt data/tanglewood.bldg data/society.crew --threaded

Run building tests:

    make test-bldg

Clean generated files:

    make clean
## Testing and Validation

- Successfully compiled on Ubuntu using GCC and Make without warnings.
- Verified sequential and multithreaded simulation execution.
- Passed all 7 automated building tests.
- Validated memory management using Valgrind in sequential mode.
- Confirmed zero memory leaks and zero memory errors, with all 140 memory allocations successfully freed.
  
## Project Information
- University: Carleton University
- Course: COMP 2401 — Introduction to Systems Programming
- Role: Software Developer (Team Project)
- Completed: December 2026
