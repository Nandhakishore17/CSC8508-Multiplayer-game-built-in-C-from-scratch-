#pragma once
#include "NavigationMap.h"
#include "Plane.h"
#include <string>
#include <vector>
namespace NCL {
	namespace CSC8503 {
		class NavigationMesh : public NavigationMap	{
		public:
			struct NavTri {
				Plane   triPlane;
				Vector3 centroid;
				float	area;
				NavTri* neighbours[3];

				int indices[3];

				NavTri() {
					area = 0.0f;
					neighbours[0] = nullptr;
					neighbours[1] = nullptr;
					neighbours[2] = nullptr;

					indices[0] = -1;
					indices[1] = -1;
					indices[2] = -1;
				}
			};

			NavigationMesh();
			NavigationMesh(const std::string&filename, const Vector3& offset = Vector3(0, 0, 0));
			~NavigationMesh();

			bool FindPath(const Vector3& from, const Vector3& to, NavigationPath& outPath) override;
			void PrintDebugInfo() const;

			// Getters for visualization
			const std::vector<NavTri>& GetAllTris() const { return allTris; }
			const std::vector<Vector3>& GetAllVerts() const {return allVerts;}

			void SetOffset(const Vector3& offset) { meshOffset = offset; }
			const Vector3& GetOffset() const { return meshOffset; }
		
		protected:
			const NavTri* GetTriForPosition(const Vector3& pos) const;

			std::vector<NavTri>		allTris;
			std::vector<Vector3>	allVerts;

			Vector3 meshOffset = Vector3(0, 0, 0);
		};
	}
}