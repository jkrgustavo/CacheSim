#include <fstream>
#include <iostream>
#include <cstdlib>

using namespace std;

typedef uint64_t u64;

struct line {
    bool valid;
    u64 tag;
};

class Cache {
private:
    uint entries;
    uint ways;
    uint sets;
    uint block_size;

    line* lines;
    uint* lru;

public:
    Cache(int size, int ways): entries(size), ways(ways) {
        sets = size / ways;
        block_size = 8;
            
        lines = new line[entries];
        lru = new uint[entries];
        memset(lines, 0, sizeof(line) * entries);

        for (int i = 0; i < entries; i++) {
            lru[i] = i % ways;
        }
    }

    ~Cache() {
        delete[] lines;
        delete[] lru;
    }

    void update_lru(int set_index, int way_index) {
        int cache_index = set_index * ways;

        int most_recent = lru[cache_index + way_index];
        
        int mru_index = -1;

        for (int i = 0; i < ways; i++) {
            if (lru[cache_index + i] == way_index) {
                mru_index = i;
                break;
            }
        }

        if (mru_index == -1) return;

        for (int i = mru_index; i < (ways - 1); i++) {
            lru[cache_index + i] = lru[cache_index + i + 1];
        }

        lru[cache_index + ways - 1] = way_index;
    }

    bool request(u64 address) {
        u64 block_num = address / block_size;

        u64 set_index = block_num % sets;
        u64 tag = block_num / sets;
        int cache_index = set_index * ways;

        for (int i = 0; i < ways; i++) {
            line line = lines[cache_index + i];

            if (line.tag == tag && line.valid) {
                update_lru(set_index, i);
                return true;
            }
        }

        int l = lru[cache_index];

        lines[cache_index + l] = { true, tag };

        update_lru(set_index, l);

        return false;
    }
};

int main(int argv, char **argc) {

    if (argv != 4) {
        cerr << "usage:\n";
        cerr << "       ./cache_sim num_entries associativity memory_reference_file\n";
        cerr << "       num_entries is a positive integer\n";
        cerr << "       associativity is a positive is a positive integer\n";
        cerr << "       memory_reference_file is the file containing address references\n";
        return 1;
    }

    int num_entries = stoi(argc[1]);
    int associativity = stoi(argc[2]);
    string ref_file = argc[3];

    ifstream in = ifstream(ref_file);
    ofstream out = ofstream("cache_sim_output");

    if (!in.is_open()) {
        cerr << "Failed to open file: '" << ref_file << "'" << endl;
        return 1;
    }

    if (!out.is_open()) {
        cerr << "Failed to open file: 'cache_sim_output'" << endl;
        return 1;
    }

    Cache cache = Cache(num_entries, associativity);

    u64 addr;
    float hits = 0;
    int requests = 0;
    while (in >> addr) {
        requests++;
        bool hit = cache.request(addr);

        out << addr << " : ";

        if (hit) {
            hits++;
            out << "HIT" << endl;
        } else {
            out << "MISS" << endl;
        }
    }

    cout << "hit rate: " << hits / requests << endl;

    in.close();
    out.close();
    return 0;
}
