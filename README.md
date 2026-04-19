# Homework 3

## To build

To build the project:

```
g++ cache_sim.cpp -o cache_sim

```

## Usage

Run the program with:
```

./cache_sim num_entries associativity memory_reference_file
```

Where `num_entries` and `associativity` are positive integers, and memory_reference_file is
a string to the file containing all simulated memory references.

The output of the program is a file called "cache_sim_output", and contains the address, whether
or not it hit one of the two cache levels, and if there was a miss, the classification.

## Limitations

The cache doesn't store actual data. While it does have blocks, nothing is stored in them and
the size of each block is hardcoded to 16. There are two levels, and because I wasn't sure if 
I could add more arguments to the program I just hardcoded the L2 to be 4x the L1, and have 
double the associativity. They are inclusive, and the only time I use the block offset is to 
rebuild the address when a line is invalidated. It also classifies the type of miss, but only 
does so with a stack and list.
