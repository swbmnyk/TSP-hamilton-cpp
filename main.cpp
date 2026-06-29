#include "graph.h"
#include <algorithm>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

namespace Color {
    const string RESET   = "\033[0m";
    const string BOLD    = "\033[1m";
    const string RED     = "\033[31m";
    const string GREEN   = "\033[32m";
    const string YELLOW  = "\033[33m";
    const string CYAN    = "\033[36m";
    const string MAGENTA = "\033[35m";
    const string WHITE   = "\033[97m";
    const string DIM     = "\033[2m";
}

static string trim(const string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    size_t b = s.find_last_not_of(" \t\r\n");
    return (a == string::npos) ? "" : s.substr(a, b - a + 1);
}

static string resolveStation(const GraphEngine& graph,
                              const string& input,
                              const vector<string>& stations)
{
    if (graph.hasStation(input)) return input;

    string lower = input;
    transform(lower.begin(), lower.end(), lower.begin(), ::tolower);

    for (const string& s : stations) {
        string sl = s;
        transform(sl.begin(), sl.end(), sl.begin(), ::tolower);
        if (sl == lower) return s;
    }

    return "";
}

static void printPath(const vector<string>& path) {
    for (size_t i = 0; i < path.size(); ++i) {
        cout << Color::BOLD << Color::CYAN << path[i] << Color::RESET;
        if (i + 1 < path.size())
            cout << Color::DIM << "  ->  " << Color::RESET;
    }
    cout << "\n";
}

static void printBanner() {
    cout << "\n";
    cout << Color::BOLD << Color::MAGENTA;
    cout << "  +==================================================+\n";
    cout << "  |             MULTI-STOP NETWORK ROUTER            |\n";
    cout << "  |    BFS (Min. Stops)  |  Dijkstra (Min. Time)     |\n";
    cout << "  +==================================================+\n";
    cout << Color::RESET << "\n";
}

static void printHelp(int stationCount = 0) {
    cout << Color::YELLOW
         << "\n  Commands available at any prompt:\n"
         << "    --list   List all ";
    if (stationCount > 0) cout << stationCount;
    else cout << "loaded";
    cout << " stations in the network\n"
         << "    --help   Show this help text\n"
         << "    --quit   Exit the planner\n\n"
         << Color::RESET;
}

static void printStationList(const vector<string>& stations) {
    cout << Color::BOLD << Color::YELLOW
         << "\n  --- All Metro Stations (" << stations.size() << ") ---\n\n"
         << Color::RESET;

    const int COLS = 3;
    size_t maxLen = 0;
    for (const string& s : stations)
        maxLen = max(maxLen, s.size());

    int i = 0;
    for (const string& s : stations) {
        cout << Color::CYAN << "  " << setw(2) << (i + 1) << ". "
             << left << setw(static_cast<int>(maxLen) + 2)
             << s << Color::RESET;
        if (++i % COLS == 0) cout << "\n";
    }
    if (i % COLS != 0) cout << "\n";
    cout << "\n";
}

static void displayResult(const RouteResult& result,
                           const string& algoLabel,
                           const string& source,
                           const string& dest,
                           long long elapsedUs)
{
    cout << "\n";
    if (!result.found) {
        cout << Color::RED << Color::BOLD
             << "  [X] No route found between \""
             << source << "\" and \"" << dest << "\".\n"
             << "      These stations appear to be on disconnected network segments.\n"
             << Color::RESET << "\n";
        return;
    }

    cout << Color::GREEN << Color::BOLD
         << "  [OK] " << algoLabel << " Route Found"
         << Color::RESET << "\n\n";

    cout << "  Route  :  ";
    printPath(result.path);

    int stops = result.stops;
    cout << "\n";
    cout << Color::WHITE << "  Stops  :  " << Color::YELLOW << Color::BOLD
         << stops << " stop" << (stops != 1 ? "s" : "")
         << Color::RESET << "\n";

    cout << Color::WHITE << "  Travel :  " << Color::YELLOW << Color::BOLD
         << result.travelTime << " minutes"
         << Color::RESET << "\n";

    double elapsedMs = elapsedUs / 1000.0;
    string perfBadge;
    string perfColor;
    if (elapsedMs < 1.0) {
        perfBadge = "[FAST]";
        perfColor = Color::GREEN;
    } else if (elapsedMs < 100.0) {
        perfBadge = "[OK]   ";
        perfColor = Color::YELLOW;
    } else {
        perfBadge = "[SLOW] ";
        perfColor = Color::RED;
    }

    cout << Color::WHITE << "  Perf   :  "
         << perfColor << Color::BOLD << perfBadge << Color::RESET
         << Color::DIM << "  " << fixed << setprecision(3) << elapsedMs << " ms"
         << "  (" << elapsedUs << " us)"
         << Color::RESET << "\n\n";

    cout << Color::DIM
         << "  -----------------------------------------------------\n"
         << Color::RESET;
}

static string readStation(const GraphEngine& graph,
                           const vector<string>& stations,
                           const string& prompt)
{
    while (true) {
        cout << Color::BOLD << prompt << Color::RESET;
        string input;

        if (!getline(cin, input)) return "__QUIT__";
        input = trim(input);

        if (input.empty()) {
            cout << Color::RED << "  [!] Station name cannot be empty.\n" << Color::RESET;
            continue;
        }

        if (input == "--quit" || input == "--exit" || input == "q") return "__QUIT__";
        if (input == "--list") { printStationList(stations); continue; }
        if (input == "--help") { printHelp(); continue; }

        string resolved = resolveStation(graph, input, stations);
        if (resolved.empty()) {
            cout << Color::RED
                 << "  [!] \"" << input << "\" is not a known station.\n"
                 << "      Type --list to see all stations, or check spelling.\n"
                 << Color::RESET;
            continue;
        }
        return resolved;
    }
}

static vector<string> readWaypoints(const GraphEngine& graph, const vector<string>& stations, 
                                    const string& source, const string& dest) {
    while (true) {
        cout << Color::BOLD << "  Waypoints (comma-separated, ENTER to skip): " << Color::RESET;
        string input;
        if (!getline(cin, input)) return {"__QUIT__"};
        input = trim(input);
        
        if (input.empty()) return {};

        if (input == "--quit" || input == "--exit" || input == "q") return {"__QUIT__"};

        stringstream ss(input);
        string token;
        vector<string> wps;
        bool allValid = true;

        while (getline(ss, token, ',')) {
            token = trim(token);
            if (token.empty()) continue;
            string resolved = resolveStation(graph, token, stations);
            if (resolved.empty()) {
                cout << Color::RED
                 << "  [!] \"" << token << "\" is not a known station.\n"
                 << Color::RESET;
                allValid = false;
                break;
            }
            wps.push_back(resolved);
        }

        if (allValid) {
            sort(wps.begin(), wps.end());
            wps.erase(unique(wps.begin(), wps.end()), wps.end());
            wps.erase(remove(wps.begin(), wps.end(), source), wps.end());
            wps.erase(remove(wps.begin(), wps.end(), dest), wps.end());
            return wps;
        }
    }
}

static void runQuery(const GraphEngine& graph, const string& source, const string& dest, const vector<string>& waypoints) {

    if (!waypoints.empty()) {
        cout << "\n" << Color::DIM << "  [INFO] Optimizing route through " 
             << waypoints.size() << " waypoint(s)..." << Color::RESET << "\n";
    }

    auto t0 = chrono::high_resolution_clock::now();
    RouteResult bfsResult = waypoints.empty() ? graph.bfs(source, dest) 
                                              : graph.multiStopRouting(source, dest, waypoints, false);
    auto t1 = chrono::high_resolution_clock::now();

    long long bfsUs = chrono::duration_cast<chrono::microseconds>(t1 - t0).count();

    cout << "\n" << Color::BOLD << Color::MAGENTA
         << "  ========== BFS - Fewest Stops ==========\n"
         << Color::RESET;
    displayResult(bfsResult, "BFS", source, dest, bfsUs);

    auto t2 = chrono::high_resolution_clock::now();
    RouteResult dijResult = waypoints.empty() ? graph.dijkstra(source, dest)
                                              : graph.multiStopRouting(source, dest, waypoints, true);
    auto t3 = chrono::high_resolution_clock::now();
    long long dijUs = chrono::duration_cast<chrono::microseconds>(t3 - t2).count();

    cout << "\n" << Color::BOLD << Color::MAGENTA
         << "  ========== Dijkstra - Fastest Route ====\n"
         << Color::RESET;
    displayResult(dijResult, "Dijkstra", source, dest, dijUs);

    long long totalUs  = bfsUs + dijUs;
    double    totalMs  = totalUs / 1000.0;
    cout << Color::BOLD << Color::CYAN
         << "  Both algorithms completed in "
         << fixed << setprecision(3) << totalMs << " ms"
         << Color::RESET
         << Color::DIM << "  (" << totalUs << " us total)" << Color::RESET << "\n";
}

int main(int argc, char* argv[]) {
#ifdef _WIN32
    system("");
#endif

    string dataFile = "network.txt";
    if (argc >= 2) dataFile = argv[1];

    printBanner();
    cout << Color::DIM << "  Loading network from: " << dataFile << "\n" << Color::RESET;

    GraphEngine graph;
    if (!graph.loadFromFile(dataFile)) {
        cerr << Color::RED
             << "\n  [FATAL] Could not load \"" << dataFile << "\".\n"
             << "          Make sure the file is in the current directory.\n"
             << Color::RESET;
        return 1;
    }

    if (graph.stationCount() == 0) {
        cerr << Color::RED << "\n  [FATAL] No stations were loaded.\n" << Color::RESET;
        return 1;
    }

    vector<string> stations = graph.allStations();

    cout << Color::GREEN << Color::BOLD << "  Network ready! " << Color::RESET
         << Color::DIM
         << stations.size() << " stations  |  " << graph.edgeCount() << " connections\n"
         << Color::RESET;

    printHelp(static_cast<int>(stations.size()));

    while (true) {
        cout << Color::BOLD << Color::MAGENTA
             << "\n  +=== New Route Query ===+\n"
             << Color::RESET;

        string source = readStation(graph, stations, "  Source station      : ");
        if (source == "__QUIT__") break;

        string dest = readStation(graph, stations, "  Destination station : ");
        if (dest == "__QUIT__") break;

        if (source == dest) {
            cout << Color::YELLOW
                 << "\n  [!] Source and destination are the same station.\n"
                 << "      You are already there!\n"
                 << Color::RESET;
            continue;
        }

        vector<string> waypoints = readWaypoints(graph, stations, source, dest);
        if (!waypoints.empty() && waypoints[0] == "__QUIT__") break;

        runQuery(graph, source, dest, waypoints);

        cout << "\n" << Color::DIM
             << "  Press ENTER to plan another route, or type --quit to exit: "
             << Color::RESET;
        string cont;
        if (!getline(cin, cont)) break;
        cont = trim(cont);
        if (cont == "--quit" || cont == "--exit" || cont == "q") break;
    }

    cout << "\n" << Color::BOLD << Color::CYAN
         << "  Thank you for using Network Router. Safe travels!\n\n"
         << Color::RESET;

    return 0;
}
