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
		//std::cout << "NavigationMesh::FindPath - Could not find start triangle for position ("
			//<< from.x << "," << from.y << "," << from.z << ")" << std::endl;
		return false;
	}

	if (!end) {
		//std::cout << "NavigationMesh::FindPath - Could not find end triangle for position ("
			//<< to.x << "," << to.y << "," << to.z << ")" << std::endl;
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
		return Maths::Vector::Length(a->centroid - b->centroid) * 1.0f;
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

	int nodesExplored = 0;
	const int MAX_NODES = 1000; // Safety limit

	while (!openSet.empty() && nodesExplored < MAX_NODES) {
		NodeData current = openSet.top();
		openSet.pop();
		nodesExplored++;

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

			std::cout << "NavigationMesh::FindPath - Found path with " << path.size()
				<< " waypoints (explored " << nodesExplored << " nodes)" << std::endl;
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

	if (nodesExplored >= MAX_NODES) {
		std::cout << "NavigationMesh::FindPath - Search limit reached!" << std::endl;
	}
	else {
		std::cout << "NavigationMesh::FindPath - No path found!" << std::endl;
	}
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
	// Stricter tolerances to avoid picking triangles on the other side of walls
	const float heightTolerance = 1.0f; // allow ~1 unit height difference
	const float baryEpsilon = 1e-4f;    // barycentric tolerance
	const float fallbackDistThreshold = 2.0f; // only use closest triangle if very close

	const NavTri* closestTri = nullptr;
	float closestDist = FLT_MAX;

	for (const NavTri& t : allTris) {
		// Quick height check to avoid triangles on very different floors/sides
		float heightDiff = fabs(pos.y - t.centroid.y);
		if (heightDiff > heightTolerance) {
			continue;
		}

		// Project point onto triangle plane
		Vector3 planePoint = t.triPlane.ProjectPointOntoPlane(pos);

		// Barycentric coordinate test in triangle plane (robust 3D -> 2D test)
		const Vector3& A = allVerts[t.indices[0]];
		const Vector3& B = allVerts[t.indices[1]];
		const Vector3& C = allVerts[t.indices[2]];

		Vector3 v0 = B - A;
		Vector3 v1 = C - A;
		Vector3 v2 = planePoint - A;

		float dot00 = Maths::Vector::Dot(v0, v0);
		float dot01 = Maths::Vector::Dot(v0, v1);
		float dot02 = Maths::Vector::Dot(v0, v2);
		float dot11 = Maths::Vector::Dot(v1, v1);
		float dot12 = Maths::Vector::Dot(v1, v2);

		float denom = dot00 * dot11 - dot01 * dot01;
		if (fabs(denom) < 1e-8f) {
			// Degenerate triangle; skip
			continue;
		}

		float invDenom = 1.0f / denom;
		float u = (dot11 * dot02 - dot01 * dot12) * invDenom;
		float v = (dot00 * dot12 - dot01 * dot02) * invDenom;

		if (u >= -baryEpsilon && v >= -baryEpsilon && (u + v) <= 1.0f + baryEpsilon) {
			// Inside triangle
			return &t;
		}

		// Track closest triangle as fallback (only if reasonably close)
		float dist = Maths::Vector::Length(pos - t.centroid);
		if (dist < closestDist) {
			closestDist = dist;
			closestTri = &t;
		}
	}

	// Use fallback only if very close
	if (closestTri && closestDist < fallbackDistThreshold) {
		//std::cout << "NavMesh: Using closest triangle (dist=" << closestDist << ") for position ("
			//<< pos.x << "," << pos.y << "," << pos.z << ") - possible edge-case" << std::endl;
		return closestTri;
	}

	//std::cout << "NavMesh: No triangle found for position (" << pos.x << "," << pos.y << "," << pos.z << ")"
		//<< " - closest was " << closestDist << " units away" << std::endl;
	return nullptr;
}