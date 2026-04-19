#include <fstream>
#include <iostream>
#include <cstdlib>
#include <list>

using namespace std;

typedef uint64_t u64;

enum class MissClass {
    HIT,
    CAPACITY,
    COMPULSORY,
    CONFLICT
};

string miss_class_to_string(MissClass c) {
    switch (c) {
        case MissClass::HIT:
            return "HIT";
        case MissClass::COMPULSORY:
            return "COMPULSORY";
        case MissClass::CAPACITY:
            return "CAPACITY";
        case MissClass::CONFLICT:
            return "CONFLICT";
        default:
            return "UNKNOWN";
    }
}

struct request_result {
    MissClass l1;
    MissClass l2;
};

struct line {
    bool valid;
    u64 tag;
};

struct evicted_line {
    bool valid;
    u64 address;
};

class Classifier {
private:
    list<u64> lru_index_stack;
    list<u64> seen;
    int entries;

public:
    Classifier(int entries): entries(entries) {}

    bool access(u64 block_num) {
        
        bool hit = false;
        int doomed = -1;
        for (int block : lru_index_stack) {
            if (block == block_num) {
                hit = true;
                doomed = block;
            }
        }

        if (hit) {
            lru_index_stack.remove(doomed);
        } else if (lru_index_stack.size() >= entries) {
            lru_index_stack.pop_back();
        }

        lru_index_stack.push_front(block_num);

        return hit;
    }

    MissClass classify(u64 block_num) {
        bool seen_before = false;
        for (int block : seen) {
            if (block == block_num) {
                seen_before = true;
            }
        }

        if (!seen_before) {
            seen.push_front(block_num);
        }

        bool lru_hit = access(block_num);
        
        if (!seen_before) {
            return MissClass::COMPULSORY;
        } else if (lru_hit) {
            return MissClass::CONFLICT;
        } else {
            return MissClass::CAPACITY;
        }
    }
};

class CacheLevel {
private:
    uint entries;
    uint ways;
    uint sets;
    uint block_size;

    line* lines;
    uint* lru;

    Classifier classifier;

    void update_lru(int set_index, int way_index) {
        int cache_index = set_index * ways;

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

public:
    CacheLevel(int size, int ways): entries(size), ways(ways), classifier(size) {
        sets = size / ways;
        block_size = 16;
            
        lines = new line[entries];
        lru = new uint[entries];
        memset(lines, 0, sizeof(line) * entries);

        for (int i = 0; i < entries; i++) {
            lru[i] = i % ways;
        }
    }

    ~CacheLevel() {
        delete[] lines;
        delete[] lru;
    }

    MissClass search(u64 address) {
        u64 block_num   = address / block_size;
        u64 set_index   = block_num % sets;
        u64 tag         = block_num / sets;
        u64 cache_index = set_index * ways;

        MissClass ret = classifier.classify(block_num);

        for (int i = 0; i < ways; i++) {
            line line = lines[cache_index + i];

            if (line.tag == tag && line.valid) {
                update_lru(set_index, i);
                classifier.classify(block_num);
                return MissClass::HIT;
            }
        }

        return ret;
    }

    evicted_line update(u64 address) {
        u64 block_num   = address / block_size;
        u64 block_index = address % block_size;
        u64 set_index   = block_num % sets;
        u64 tag         = block_num / sets;
        u64 cache_index = set_index * ways;

        evicted_line ev = { false, 0 };

        for (int i = 0; i < ways; i++) {
            line line = lines[cache_index + i];

            if (line.tag == tag && line.valid) {
                update_lru(set_index, i);
                return ev;
            }
        }

        for (int i = 0; i < ways; i++) {
            line line = lines[cache_index + i];

            if (!line.valid) {
                lines[cache_index + i] = { true, tag };
                update_lru(set_index, i);
                return ev;
            }
        }

        int l = lru[cache_index];
        line doomed = lines[cache_index + l];

        if (lines[cache_index + l].valid) {
            u64 ev_tag       = doomed.tag;
            u64 ev_block_num = ev_tag * sets + set_index;
            u64 ev_address   = ev_block_num * block_size + block_index;

            ev = { true, ev_address };
        }

        lines[cache_index + l] = { true, tag };
        update_lru(set_index, l);
        return ev;
    }

    void invalidate(u64 address) {
        u64 block_num   = address / block_size;
        u64 set_index   = block_num % sets;
        u64 tag         = block_num / sets;
        u64 cache_index = set_index * ways;

        for (int i = 0; i < ways; i++) {
            line line = lines[cache_index + i];

            if (line.tag == tag && line.valid) {
                lines[cache_index + i].valid = false;
            }
        }

    }
};

class Cache {
private:
    CacheLevel l1;
    CacheLevel l2;

public:
    Cache(int num_entries, int associativity): 
        l1(num_entries, associativity),
        l2(num_entries * 4, associativity * 2)
    {}

    request_result request(u64 address) {

        request_result res = { MissClass::HIT, MissClass::HIT };

        MissClass l1_class = l1.search(address);
        if (l1_class == MissClass::HIT) {
            return { l1_class, MissClass::HIT };
        }

        MissClass l2_class = l2.search(address);
        if (l2_class == MissClass::HIT) {
            l1.update(address);

            return { l1_class, l2_class};
        }

        evicted_line ev = l2.update(address);
        if (ev.valid) {
            l1.invalidate(ev.address);
        }

        l1.update(address);

        return { l1_class, l2_class };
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

        request_result result = cache.request(addr);

        bool hit_both =
            result.l1 == MissClass::HIT ||
            result.l2 == MissClass::HIT;

        if (hit_both) {
            hits++;
        }

        out << addr << " : ";

        if (result.l1 == MissClass::HIT) {
            out << "HIT L1";
        } else if (result.l2 == MissClass::HIT) {
            out << "MISS L1 " << miss_class_to_string(result.l1) << ", HIT L2";

        } else {
            out << "MISS L1 " << miss_class_to_string(result.l1) 
                << ", MISS L2 " << miss_class_to_string(result.l2);
        }

        out << endl;
    }

    cout << "hit rate: " << hits / requests << endl;

    in.close();
    out.close();
    return 0;
}
