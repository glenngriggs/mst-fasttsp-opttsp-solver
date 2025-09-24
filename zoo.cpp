// IDENTIFIER  = 3E33912F8BAA7542FC4A1585D2DB6FE0312725B9

#include <algorithm>
#include <getopt.h>
#include <iostream>
#include <vector>
#include <iostream>
#include <limits>
#include <cmath>
#include <queue>

using namespace std;

enum Mode { NONE, MST, FASTTSP, OPTTSP };
Mode selected_mode = NONE;

struct Coords {
    int x;
    int y;
    char type; 
};

struct PrimData {
    double d;
    int32_t p;
    bool k;
    PrimData() : d{std::numeric_limits<double>::infinity()}, p{-1}, k{false} {};
};

void printHelp(const char *command) {
    cout << "Usage: " << command << " [options] < inputfile\n";
    cout << "Options:\n";
    cout << "  -h, --help              Show this help message and exit\n";
    cout << "  -m, --mode {MST|FASTTSP|OPTTSP}\n";
}

void parseOptions(int argc, char **argv) {
    int choice;
    int index = 0;
    static struct option long_options[] = {
        {"help", no_argument, nullptr, 'h'},
        {"mode", required_argument, nullptr,'m'},
        {nullptr, 0, nullptr, '\0'}
    };

    while ((choice = getopt_long(argc, argv, "hm:", long_options, &index)) != -1) {
        switch (choice) {
        case 'h':
            printHelp(argv[0]);
            exit(0);
        case 'm':
            if      (string(optarg) == "MST")     selected_mode = MST;
            else if (string(optarg) == "FASTTSP") selected_mode = FASTTSP;
            else if (string(optarg) == "OPTTSP")  selected_mode = OPTTSP;
            else {
                cerr << "Error: Invalid mode\n";
                exit(1);
            }
            break;
        default:
            cerr << "Error: Invalid command line option\n";
            exit(1);
        }
    }
}

char determine_area(int &x, int &y) {
    if ((x == 0 && y == 0) || (x < 0 && y == 0) || (x == 0 && y < 0)) {
        return 'B';  // Wall (Border)
    } else if (x < 0 && y < 0) {
        return 'W';  // Wild
    } else {
        return 'S';  // Safe
    }
}

// Basic Euclidean distance
double euclidean_distance(const Coords &a, const Coords &b) {
    long dx = (long)a.x - b.x;
    long dy = (long)a.y - b.y;
    return sqrt((double)(dx*dx + dy*dy));
}

double distance_with_restrictions(const Coords &a, const Coords &b) {
    // same area => allowed
    if (a.type == b.type) return euclidean_distance(a, b);

    // if either is 'B' => allowed
    if (a.type == 'B' || b.type == 'B') return euclidean_distance(a, b);
    //disallowed
    return numeric_limits<double>::infinity();
}

void mst(const vector<Coords> &cages) {
    int n = (int)cages.size();
    vector<bool> in_mst(n, false);
    vector<double> dist(n, numeric_limits<double>::infinity());
    vector<int> parent(n, -1);

    dist[0] = 0.0;

    for (int i = 0; i < n; ++i) {
        // Find the unused vertex with the smallest distance
        int u = -1;
        double min_dist = numeric_limits<double>::infinity();

        for (int j = 0; j < n; ++j) {
            if (!in_mst[j] && dist[j] < min_dist) {
                min_dist = dist[j];
                u = j;
            }
        }

        if (u == -1) {
            cerr << "Cannot construct MST\n";
            exit(1);
        }

        in_mst[u] = true;

        // Update distances
        for (int v = 0; v < n; ++v) {
            if (!in_mst[v]) {
                double d = distance_with_restrictions(cages[u], cages[v]);
                if (d < dist[v]) {
                    dist[v] = d;
                    parent[v] = u;
                }
            }
        }
    }

    // Sum MST weight
    double total_weight = 0.0;
    for (int i = 1; i < n; ++i) {
        total_weight += dist[i];
    }

    cout << fixed;
    cout.precision(2);
    cout << total_weight << '\n';

    // Print edges
    for (int i = 1; i < n; ++i) {
        int u = parent[i], v = i;
        if (u > v) swap(u, v);
        cout << u << ' ' << v << '\n';
    }
}



static vector<vector<double>> distMatrix;

static vector<int> best_path;
static double best_cost = numeric_limits<double>::infinity();



pair<int, double> find_best_insertion(const vector<int>& route, int to_insert,
const vector<vector<double>>& dist) {
int best_pos = -1;
double min_increase = numeric_limits<double>::infinity();

for (size_t pos = 0; pos + 1 < route.size(); ++pos) {
int from = route[pos];
int to = route[pos + 1];

double existing = dist[from][to];
double added = dist[from][to_insert] + dist[to_insert][to];
double increase = added - existing;

if (increase < min_increase) {
min_increase = increase;
best_pos = static_cast<int>(pos) + 1;
}
}

return {best_pos, min_increase};
}


void fasttsp(const vector<Coords>& cages) {
    int n = (int)cages.size();
    vector<int> tour = {0, 1, 0};  // Initial cycle: 0 → 1 → 0
    double total_cost = euclidean_distance(cages[0], cages[1]) +
                        euclidean_distance(cages[1], cages[0]);

    // Arbitrary Insertion: Insert remaining points in order
    for (int count = 2; count < n; ++count) {
        int best_insert_pos = -1;
        double min_cost_increase = numeric_limits<double>::infinity();

        // Try inserting k between every pair in the tour
        for (size_t i = 0; i < tour.size() - 1; ++i) {
            double d1 = euclidean_distance(cages[tour[i]], cages[tour[i + 1]]);
            double d2 = euclidean_distance(cages[tour[i]], cages[count]) + euclidean_distance(cages[count], cages[tour[i + 1]]);

            double d = d2- d1;

            if (d < min_cost_increase) {
                min_cost_increase = d;
                best_insert_pos = ((int)i) + 1;
            }
        }

        tour.insert(tour.begin() + best_insert_pos, count);
        total_cost += min_cost_increase;
    }


    cout << fixed;
    cout.precision(2);
    cout << total_cost << '\n';

    // Print final tour (excluding last 0 if needed)
    for (size_t i = 0; i < tour.size() - 1; ++i) {
        cout << tour[i] << ' ';
    }
    cout << '\n';
}


pair<vector<int>, double> run_fasttsp_internal(const vector<Coords>& cages) {
    int n = static_cast<int>(cages.size());
    vector<int> route = {0, 1, 0};
    double total_cost = distMatrix[0][1] + distMatrix[1][0];

    for (int next = 2; next < n; ++next) {
        auto [pos, cost] = find_best_insertion(route, next, distMatrix);
        route.insert(route.begin() + pos, next);
        total_cost += cost;
    }

    route.pop_back(); // consistent with opttsp format
    return {route, total_cost};
}


bool promising(const vector<int> &path, int permLen, double currentCost){
    int n = (int)path.size();
    if (permLen == n) {
        return (currentCost < best_cost);
    }

    int start = path[0];
    int last  = path[permLen-1];

    double bestStart = numeric_limits<double>::infinity();
    double bestLast  = numeric_limits<double>::infinity();

    static vector<double> key(3000);
    static vector<char>   used(3000);

    int unused = n - permLen;
    for (int i = 0; i < unused; ++i) {
        key[i] = numeric_limits<double>::infinity();
        used[i] = 0;
    }

    auto idxToV = [&](int k){ return path[permLen + k]; };

    key[0] = 0.0;
    double mstCost = 0.0;

    for (int iter = 0; iter < unused; ++iter) {
        int u = -1;
        for (int k = 0; k < unused; ++k) {
            if (!used[k] && (u == -1 || key[k] < key[u])) {
                u = k;
            }
        }
        used[u] = 1;
        mstCost += key[u];

        int vGlobal = idxToV(u);
        bestStart = min(bestStart, distMatrix[start][vGlobal]);
        bestLast  = min(bestLast,  distMatrix[last][vGlobal]);

        for (int v = 0; v < unused; ++v) {
            if (used[v]) continue;
            double d = distMatrix[vGlobal][ idxToV(v) ];
            if (d < key[v]) key[v] = d;
        }
    }

    double lower_bound = currentCost + mstCost + bestStart + bestLast;
    return (lower_bound < best_cost - 1e-9);
}

   void genPerms(vector<int> &path, int perm_len, double current_cost){
       int n = (int)path.size();
   
       if (perm_len == n) {
           current_cost += distMatrix[path[n-1]][ path[0] ];
           if (current_cost < best_cost) {
               best_cost = current_cost;
               best_path = path;
           }
           return;                
       }
   
       if (!promising(path, perm_len, current_cost))
           return;
   
       struct Cand { int idx; double d; };
       vector<Cand> cand;
       cand.reserve(n - perm_len);
       int from = path[perm_len - 1];
       for (int i = perm_len; i < n; ++i)
           cand.push_back({i, distMatrix[from][ path[i] ]});
   
       sort(cand.begin(), cand.end(),
            [](const Cand &a, const Cand &b){ return a.d < b.d; });
   
       for (const auto &c : cand) {
           int i = c.idx;
           swap(path[perm_len], path[i]);
           double added = distMatrix[path[perm_len - 1]][ path[perm_len] ];
           genPerms(path, perm_len + 1, current_cost + added);
           swap(path[perm_len], path[i]);          // back‑track
       }
   }
   

void opttsp(const vector<Coords> &cages) {
    // Use FASTTSP to get an initial feasible path (upper bound).
    auto [tour, cost] = run_fasttsp_internal(cages);

    // 'tour' has no trailing 0
    best_path = tour; // store
    best_cost = cost; // store

    genPerms(tour, 1, 0.0);

    // Finally print best_cost and best_path
    cout << fixed;
    cout.precision(2);
    cout << best_cost << '\n';
    for (int idx : best_path) {
        cout << idx << ' ';
    }
    cout << '\n';
}

int main(int argc, char **argv) {
    ios_base::sync_with_stdio(false);
    parseOptions(argc, argv);

    int num_vertices;
    cin >> num_vertices;
    vector<Coords> cages;
    cages.reserve(num_vertices);

    for (int i = 0; i < num_vertices; ++i) {
        int x, y;
        cin >> x >> y;
        if (selected_mode == MST) {
            cages.push_back({x, y, determine_area(x,y)});
        } else {
            // For TSP modes, just store 'S' to skip the area logic
            cages.push_back({x, y, 'S'});
        }
    }

    // If we are in FASTTSP or OPTTSP, build the distance matrix  // took off fasttsp selected_mode == FASTTSP || 
    if (selected_mode == OPTTSP) {
        distMatrix.assign(num_vertices, vector<double>(num_vertices, 0.0));
        for (int i = 0; i < num_vertices; ++i) {
            for (int j = i+1; j < num_vertices; ++j) {
                long dx = (long)cages[i].x - cages[j].x;
                long dy = (long)cages[i].y - cages[j].y;
                double d = sqrt((double)(dx*dx + dy*dy));
                distMatrix[i][j] = d;
                distMatrix[j][i] = d;
            }
        }
    }

    switch (selected_mode) {
    case MST:
        mst(cages);
        break;
    case FASTTSP:
        fasttsp(cages);
        break;
    case OPTTSP:
        opttsp(cages);
        break;
    default:
        cerr << "Error: Invalid mode\n";
        return 1;
    }

    return 0;
}
