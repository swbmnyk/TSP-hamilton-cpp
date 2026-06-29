#include "graph.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <limits>
#include <queue>
#include <sstream>
#include <stdexcept>

using namespace std;

static string trim(const string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    size_t end   = s.find_last_not_of(" \t\r\n");
    if (start == string::npos) return "";
    return s.substr(start, end - start + 1);
}

int GraphEngine::getOrCreateId(const string& name) {
    auto it = nameToId_.find(name);
    if (it != nameToId_.end()) {
        return it->second;
    }

    int id = static_cast<int>(idToName_.size());
    nameToId_[name] = id;
    idToName_.push_back(name);
    adj_.emplace_back();
    return id;
}

bool GraphEngine::loadFromFile(const string& filename) {
    ifstream file(filename);
    if (!file.is_open()) {
        cerr << "[ERROR] Cannot open file: " << filename << "\n";
        return false;
    }

    string line;
    int lineNum = 0;
    int skipped = 0;

    while (getline(file, line)) {
        ++lineNum;
        line = trim(line);

        if (line.empty() || line[0] == '#') continue;

        stringstream ss(line);
        string stationA, stationB, weightStr;

        if (!getline(ss, stationA, ',') ||
            !getline(ss, stationB, ',') ||
            !getline(ss, weightStr, ',')) {
            cerr << "[WARN] Malformed line " << lineNum << ": \"" << line << "\" -- skipped.\n";
            ++skipped;
            continue;
        }

        stationA  = trim(stationA);
        stationB  = trim(stationB);
        weightStr = trim(weightStr);

        if (stationA.empty() || stationB.empty()) {
            cerr << "[WARN] Empty station name on line " << lineNum << " -- skipped.\n";
            ++skipped;
            continue;
        }

        int weight = 0;
        try {
            size_t pos;
            weight = stoi(weightStr, &pos);
            if (pos != weightStr.size())
                throw invalid_argument("trailing chars");
        } catch (...) {
            cerr << "[WARN] Invalid weight \"" << weightStr << "\" on line " << lineNum << " -- skipped.\n";
            ++skipped;
            continue;
        }

        if (weight <= 0) {
            cerr << "[WARN] Non-positive weight on line " << lineNum << " -- skipped.\n";
            ++skipped;
            continue;
        }

        string keyA = stationA < stationB ? stationA : stationB;
        string keyB = stationA < stationB ? stationB : stationA;
        string edgeKey = keyA + "||" + keyB;

        if (edgeSet_.count(edgeKey)) {
            ++skipped;
            continue;
        }
        edgeSet_[edgeKey] = true;
        ++edgeCount_;

        int idA = getOrCreateId(stationA);
        int idB = getOrCreateId(stationB);

        adj_[idA].push_back({idB, weight});
        adj_[idB].push_back({idA, weight});
    }

    cout << "[INFO] Loaded " << stationCount() << " stations and "
         << edgeCount_ << " unique edges";
    if (skipped > 0) cout << " (" << skipped << " lines skipped)";
    cout << ".\n";

    return true;
}

vector<string> GraphEngine::reconstructPath(const vector<int>& parent, int srcId, int dstId) const {
    vector<string> path;
    for (int cur = dstId; cur != -1; cur = parent[cur]) {
        path.push_back(idToName_[cur]);
        if (cur == srcId) break;
    }
    reverse(path.begin(), path.end());
    return path;
}

int GraphEngine::calculatePathTime(const vector<string>& path) const {
    int totalTime = 0;
    if (path.size() < 2) return 0;

    for (size_t i = 0; i < path.size() - 1; ++i) {
        int u = nameToId_.at(path[i]);
        int v = nameToId_.at(path[i+1]);
        for (const Edge& edge : adj_[u]) {
            if (edge.destination == v) {
                totalTime += edge.weight;
                break;
            }
        }
    }
    return totalTime;
}

RouteResult GraphEngine::bfs(const string& source, const string& destination) const {
    RouteResult result;
    result.found      = false;
    result.stops      = 0;
    result.travelTime = 0;

    auto srcIt = nameToId_.find(source);
    auto dstIt = nameToId_.find(destination);
    if (srcIt == nameToId_.end() || dstIt == nameToId_.end()) return result;

    int srcId = srcIt->second;
    int dstId = dstIt->second;

    if (srcId == dstId) {
        result.found = true;
        result.path  = {source};
        return result;
    }

    int n = static_cast<int>(adj_.size());
    vector<bool> visited(n, false);
    vector<int>  parent(n, -1);
    vector<int>  dist(n, -1);

    queue<int> q;
    visited[srcId] = true;
    dist[srcId]    = 0;
    q.push(srcId);

    while (!q.empty()) {
        int cur = q.front();
        q.pop();

        if (cur == dstId) {
            result.found      = true;
            result.path       = reconstructPath(parent, srcId, dstId);
            result.stops      = static_cast<int>(result.path.size()) - 1;
            result.travelTime = calculatePathTime(result.path);
            return result;
        }

        for (const Edge& edge : adj_[cur]) {
            if (!visited[edge.destination]) {
                visited[edge.destination] = true;
                parent[edge.destination]  = cur;
                dist[edge.destination]    = dist[cur] + 1;
                q.push(edge.destination);
            }
        }
    }

    return result;
}

RouteResult GraphEngine::dijkstra(const string& source, const string& destination) const {
    RouteResult result;
    result.found      = false;
    result.stops      = 0;
    result.travelTime = 0;

    auto srcIt = nameToId_.find(source);
    auto dstIt = nameToId_.find(destination);
    if (srcIt == nameToId_.end() || dstIt == nameToId_.end()) return result;

    int srcId = srcIt->second;
    int dstId = dstIt->second;

    if (srcId == dstId) {
        result.found = true;
        result.path  = {source};
        return result;
    }

    int n   = static_cast<int>(adj_.size());
    int INF = numeric_limits<int>::max();

    vector<int>  dist(n, INF);
    vector<int>  parent(n, -1);
    vector<bool> finalized(n, false);

    using P = pair<int, int>;
    priority_queue<P, vector<P>, greater<P>> pq;

    dist[srcId] = 0;
    pq.push({0, srcId});

    while (!pq.empty()) {
        int u = pq.top().second;
        pq.pop();

        if (finalized[u]) continue;
        finalized[u] = true;

        if (u == dstId) break;

        for (const Edge& edge : adj_[u]) {
            int v       = edge.destination;
            int newDist = dist[u] + edge.weight;

            if (!finalized[v] && newDist < dist[v]) {
                dist[v]   = newDist;
                parent[v] = u;
                pq.push({newDist, v});
            }
        }
    }

    if (dist[dstId] == INF) return result;

    result.found      = true;
    result.path       = reconstructPath(parent, srcId, dstId);
    result.stops      = static_cast<int>(result.path.size()) - 1;
    result.travelTime = dist[dstId];
    return result;
}

RouteResult GraphEngine::multiStopRouting(const string& source, const string& destination, 
                                         vector<string> waypoints, bool useDijkstra) const {
    RouteResult bestResult;
    bestResult.found      = false;
    bestResult.stops      = numeric_limits<int>::max();
    bestResult.travelTime = numeric_limits<int>::max();

    if (!hasStation(source) || !hasStation(destination)) return bestResult;
    for (const string& wp : waypoints) {
        if (!hasStation(wp)) return bestResult;
    }

    sort(waypoints.begin(), waypoints.end());

    unordered_map<string, RouteResult> cache;
    auto getRoute = [&](const string& u, const string& v) {
        string key = u + "||" + v;
        if (cache.count(key) == 0) {
            cache[key] = useDijkstra ? dijkstra(u, v) : bfs(u, v);
        }
        return cache[key];
    };

    do {
        vector<string> seq;
        seq.push_back(source);
        for (const string& wp : waypoints) seq.push_back(wp);
        seq.push_back(destination);

        int currentStops = 0;
        int currentTime  = 0;
        bool valid = true;
        vector<string> currentPath;

        for (size_t i = 0; i < seq.size() - 1; ++i) {
            RouteResult segment = getRoute(seq[i], seq[i+1]);
            if (!segment.found) {
                valid = false;
                break;
            }
            currentStops += segment.stops;
            currentTime  += segment.travelTime;
            
            if (currentPath.empty()) {
                currentPath = segment.path;
            } else {
                currentPath.insert(currentPath.end(), segment.path.begin() + 1, segment.path.end());
            }
        }

        int costToCompare     = useDijkstra ? currentTime : currentStops;
        int bestCostToCompare = useDijkstra ? bestResult.travelTime : bestResult.stops;

        if (valid && costToCompare < bestCostToCompare) {
            bestResult.found      = true;
            bestResult.stops      = currentStops;
            bestResult.travelTime = currentTime;
            bestResult.path       = currentPath;
        }

    } while (next_permutation(waypoints.begin(), waypoints.end()));

    return bestResult;
}

bool GraphEngine::hasStation(const string& name) const {
    return nameToId_.count(name) > 0;
}

int GraphEngine::stationCount() const {
    return static_cast<int>(idToName_.size());
}

int GraphEngine::edgeCount() const {
    return edgeCount_;
}

vector<string> GraphEngine::allStations() const {
    vector<string> stations(idToName_.begin(), idToName_.end());
    sort(stations.begin(), stations.end());
    return stations;
}
