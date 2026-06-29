#pragma once

#include <string>
#include <vector>
#include <unordered_map>

using namespace std;

struct Edge {
    int destination;
    int weight;
};

struct RouteResult {
    vector<string> path;
    int  stops;
    int  travelTime;
    bool found;
};

class GraphEngine {
public:
    bool loadFromFile(const string& filename);

    RouteResult bfs(const string& source, const string& destination) const;
    RouteResult dijkstra(const string& source, const string& destination) const;
    RouteResult multiStopRouting(const string& source, const string& destination, 
                                 vector<string> waypoints, bool useDijkstra) const;

    bool hasStation(const string& name) const;
    vector<string> allStations() const;
    int stationCount() const;
    int edgeCount() const;

private:
    int getOrCreateId(const string& name);
    vector<string> reconstructPath(const vector<int>& parent, int sourceId, int destId) const;
    int calculatePathTime(const vector<string>& path) const;

    unordered_map<string, int> nameToId_;
    vector<string> idToName_;
    vector<vector<Edge>> adj_;
    unordered_map<string, bool> edgeSet_;
    int edgeCount_ = 0;
};
