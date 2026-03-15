/*
Part of Newcastle University's Game Engineering source code.

Use as you see fit!

Comments and queries to: richard-gordon.davison AT ncl.ac.uk
https://research.ncl.ac.uk/game/
*/
#pragma once
#include "Matrix.h"
#include <span>

namespace NCL::Rendering {
using UniqueMeshAnim = std::unique_ptr<class MeshAnimation>;
using SharedMeshAnim = std::shared_ptr<class MeshAnimation>;

class MeshAnimation {
public:
  MeshAnimation();
  MeshAnimation(size_t jointCount, size_t frameCount, float frameRate,
                std::vector<Maths::Matrix4> &frames);
  MeshAnimation(const std::string &filename);

  ~MeshAnimation() = default;

  [[nodiscard]] size_t GetJointCount() const { return jointCount; }

  [[nodiscard]] size_t GetFrameCount() const { return frameCount; }

  [[nodiscard]] float GetFrameRate() const { return frameRate; }

  [[nodiscard]] float GetFrameTime() const { return 1.0f / frameRate; }

  [[nodiscard]] float GetAnimationTime() const {
    return frameCount / (float)frameRate;
  }

  [[nodiscard]] const std::span<const Maths::Matrix4>
  GetJointData(size_t frame) const;

protected:
  size_t jointCount;
  size_t frameCount;
  float frameRate;

  std::vector<Maths::Matrix4> allJoints;
};
} // namespace NCL::Rendering
