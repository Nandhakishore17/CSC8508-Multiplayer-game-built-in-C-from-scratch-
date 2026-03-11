#include "NavigationMesh.h"
#include "Assets.h"
#include "Maths.h"
#include <fstream>
#include <queue>
#include <unordered_map>
#include <algorithm>
using namespace NCL;
using namespace CSC8503;
using namespace std;

NavigationMesh::NavigationMesh()
{
}

NavigationMesh::NavigationMesh(const std::string&filename, const Vector3& offset)
	: meshOffset(offset)
{
	ifstream file(Assets::DATADIR + filename);

	if (!file.is_open()) {
		std::cout << "Failed to open navigation mesh file: " << Assets::DATADIR + filename << std::endl;
		return;
	}

	int numVertices = 0;
	int numIndices	= 0;

	file >> numVertices;
	file >> numIndices;

	std::cout << "Loading navigation mesh: " << filename << std::endl;
	std::cout << "Vertices: " << numVertices << ", Indices: " << numIndices << std::endl;

	for (int i = 0; i < numVertices; ++i) {
		Vector3 vert;
		file >> vert.x;
		file >> vert.y;
		file >> vert.z;

		allVerts.emplace_back(vert);
	}

	// MOVED: Apply offset to vertices BEFORE creating triangles
	for (auto& vert : allVerts) {
		vert += meshOffset;
	}

	allTris.resize(numIndices / 3);

	for (int i = 0; i < allTris.size(); ++i) {
		NavTri* tri = &allTris[i];
		file >> tri->indices[0];
		file >> tri->indices[1];
		file >> tri->indices[2];

		tri->centroid = allVerts[tri->indices[0]] +
			allVerts[tri->indices[1]] +
			allVerts[tri->indices[2]];

		tri->centroid = allTris[i].centroid / 3.0f;

		tri->triPlane = Plane::PlaneFromTri(allVerts[tri->indices[0]],
			allVerts[tri->indices[1]],
			allVerts[tri->indices[2]]);

		tri->area = Maths::AreaofTri3D(allVerts[tri->indices[0]], allVerts[tri->indices[1]], allVerts[tri->indices[2]]);
	}
	for (int i = 0; i < allTris.size(); ++i) {
		NavTri* tri = &allTris[i];
		for (int j = 0; j < 3; ++j) {
			int index = 0;
			file >> index;
			if (index != -1) {
				tri->neighbours[j] = &allTris[index];
			}
		}
	}

	std::cout << "Successfully loaded " << allTris.size() << " triangles" << std::endl;

	// Recalculate centroids with offset
	for (auto& tri : allTris) {
		tri.centroid = allVerts[tri.indices[0]] +
			allVerts[tri.indices[1]] +
			allVerts[tri.indices[2]];
		tri.centroid = tri.centroid / 3.0f;
	}
}

NavigationMesh::~NavigationMesh()
{
}

bool NavigationMesh::FindPath(const Vector3& from, const Vector3& to, NavigationPath& outPath) {
	const NavTri* start = GetTriForPosition(from);
	const NavTri* end = GetTriForPosition(to);

	if (!start) {
		std::cout << "NavigationMesh::FindPath - Could not find start triangle for position ("
			<< from.x << "," << from.y << "," << from.z << ")" << std::endl;
		return false;
	}

	if (!end) {
		std::cout << "NavigationMesh::FindPath - Could not find end triangle for position ("
			<< to.x << "," << to.y << "," << to.z << ")" << std::endl;
		return false;
	}

	if (start == end) {
		// Same triangle, just add the destination
		outPath.PushWaypoint(to);
		return true;
	}

	// A* pathfinding
	struct NodeData {
		const NavTri* tri;
		float gCost;  // Cost from start
		float hCost;  // Heuristic cost to end
		float fCost() const { return gCost + hCost; }
		const NavTri* parent;
	};

	auto heuristic = [](const NavTri* a, const NavTri* b) -> float {
		// Reduce heuristic weight to make A* explore more paths
		return Maths::Vector::Length(a->centroid - b->centroid) * 0.5f;
		};

	auto compare = [](const NodeData& a, const NodeData& b) {
		return a.fCost() > b.fCost(); // Min heap
		};

	std::priority_queue<NodeData, std::vector<NodeData>, decltype(compare)> openSet(compare);
	std::unordered_map<const NavTri*, NodeData> nodeMap;

	// Initialize start node
	NodeData startNode;
	startNode.tri = start;
	startNode.gCost = 0.0f;
	startNode.hCost = heuristic(start, end);
	startNode.parent = nullptr;

	openSet.push(startNode);
	nodeMap[start] = startNode;

	std::unordered_map<const NavTri*, bool> closedSet;

	while (!openSet.empty()) {
		NodeData current = openSet.top();
		openSet.pop();

		// Skip if already processed
		if (closedSet[current.tri]) {
			continue;
		}

		closedSet[current.tri] = true;

		// Found the goal
		if (current.tri == end) {
			// Reconstruct path
			std::vector<Vector3> path;
			const NavTri* pathNode = end;

			// Add final destination
			path.push_back(to);

			// Trace back through centroids
			while (pathNode != nullptr && pathNode != start) {
				path.push_back(pathNode->centroid);
				auto it = nodeMap.find(pathNode);
				if (it != nodeMap.end() && it->second.parent != nullptr) {
					pathNode = it->second.parent;
				}
				else {
					break;
				}
			}

			// Add start position
			path.push_back(from);

			// Reverse path (we built it backwards)
			std::reverse(path.begin(), path.end());

			// Add to output path
			for (const auto& waypoint : path) {
				outPath.PushWaypoint(waypoint);
			}

			std::cout << "NavigationMesh::FindPath - Found path with " << path.size() << " waypoints" << std::endl;
			return true;
		}

		// Check all neighbors
		for (int i = 0; i < 3; ++i) {
			const NavTri* neighbor = current.tri->neighbours[i];
			if (!neighbor || closedSet[neighbor]) {
				continue;
			}

			float tentativeGCost = current.gCost +
				Maths::Vector::Length(current.tri->centroid - neighbor->centroid);

			// Check if we found a better path to this neighbor
			auto it = nodeMap.find(neighbor);
			if (it == nodeMap.end() || tentativeGCost < it->second.gCost) {
				NodeData neighborNode;
				neighborNode.tri = neighbor;
				neighborNode.gCost = tentativeGCost;
				neighborNode.hCost = heuristic(neighbor, end);
				neighborNode.parent = current.tri;

				nodeMap[neighbor] = neighborNode;
				openSet.push(neighborNode);
			}
		}
	}

	std::cout << "NavigationMesh::FindPath - No path found!" << std::endl;
	return false;
}

void NavigationMesh::PrintDebugInfo() const {
	if (allVerts.empty()) {
		std::cout << "NavMesh: No vertices loaded!" << std::endl;
		return;
	}

	Vector3 minBounds(FLT_MAX, FLT_MAX, FLT_MAX);
	Vector3 maxBounds(-FLT_MAX, -FLT_MAX, -FLT_MAX);

	for (const auto& v : allVerts) {
		minBounds.x = std::min(minBounds.x, v.x);
		minBounds.y = std::min(minBounds.y, v.y);
		minBounds.z = std::min(minBounds.z, v.z);
		maxBounds.x = std::max(maxBounds.x, v.x);
		maxBounds.y = std::max(maxBounds.y, v.y);
		maxBounds.z = std::max(maxBounds.z, v.z);
	}

	std::cout << "=== NavMesh Debug Info ===" << std::endl;
	std::cout << "Triangles: " << allTris.size() << std::endl;
	std::cout << "Vertices: " << allVerts.size() << std::endl;
	std::cout << "Bounds Min: (" << minBounds.x << ", " << minBounds.y << ", " << minBounds.z << ")" << std::endl;
	std::cout << "Bounds Max: (" << maxBounds.x << ", " << maxBounds.y << ", " << maxBounds.z << ")" << std::endl;
	std::cout << "Center: (" << (minBounds.x + maxBounds.x) / 2 << ", "
		<< (minBounds.y + maxBounds.y) / 2 << ", "
		<< (minBounds.z + maxBounds.z) / 2 << ")" << std::endl;
	std::cout << "Offset: (" << meshOffset.x << ", " << meshOffset.y << ", " << meshOffset.z << ")" << std::endl;
	std::cout << "==========================" << std::endl;
}

/*
If you have triangles on top of triangles in a full 3D environment, you'll need to change this slightly,
as it is currently ignoring height. You might find tri/plane raycasting is handy.
*/

const NavigationMesh::NavTri* NavigationMesh::GetTriForPosition(const Vector3& pos) const {
	// Try with larger tolerance first for height differences
	const float heightTolerance = 5.0f; // Allow 5 units height difference

	const NavTri* closestTri = nullptr;
	float closestDist = FLT_MAX;

	for (const NavTri& t : allTris) {
		// Check if position is roughly at the right height
		float heightDiff = abs(pos.y - t.centroid.y);
		if (heightDiff > heightTolerance) {
			continue;
		}

		Vector3 planePoint = t.triPlane.ProjectPointOntoPlane(pos);

		float ta = Maths::AreaofTri3D(allVerts[t.indices[0]], allVerts[t.indices[1]], planePoint);
		float tb = Maths::AreaofTri3D(allVerts[t.indices[1]], allVerts[t.indices[2]], planePoint);
		float tc = Maths::AreaofTri3D(allVerts[t.indices[2]], allVerts[t.indices[0]], planePoint);

		float areaSum = ta + tb + tc;
		float areaDiff = abs(areaSum - t.area);

		if (areaDiff < 0.1f) { // Inside triangle (increased tolerance)
			return &t;
		}

		// Track closest triangle as fallback
		float dist = Maths::Vector::Length(pos - t.centroid);
		if (dist < closestDist) {
			closestDist = dist;
			closestTri = &t;
		}
	}

	// no exact match?, use closest triangle if it's reasonably close
	if (closestTri && closestDist < 10.0f) {
		std::cout << "NavMesh: Using closest triangle (dist=" << closestDist << ") for position ("
			<< pos.x << "," << pos.y << "," << pos.z << ")" << std::endl;
		return closestTri;
	}

	std::cout << "NavMesh: No triangle found for position (" << pos.x << "," << pos.y << "," << pos.z << ")"
		<< " - closest was " << closestDist << " units away" << std::endl;
	return nullptr;
}