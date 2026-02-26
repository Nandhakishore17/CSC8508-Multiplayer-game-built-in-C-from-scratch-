/*
Part of Newcastle University's Game Engineering source code.

Use as you see fit!

Comments and queries to: richard-gordon.davison AT ncl.ac.uk
https://research.ncl.ac.uk/game/
*/
#pragma once
#include "Vector.h"

namespace NCL {
  using namespace Maths;
  namespace Rendering {

    class Texture {
    public:
      virtual ~Texture();

      [[nodiscard]] Vector2ui GetDimensions() const { return dimensions; }

      [[nodiscard]] uint32_t GetAssetID() const { return assetID; }

      void SetAssetID(uint32_t newID) { assetID = newID; }

      [[nodiscard]] uint32_t GetIndex() const { return index; }
      void SetIndex(uint32_t newIndex) { index = newIndex; }

      virtual void label(const std::string& label) {}

    protected:
      Texture();

      Vector2ui dimensions;
      uint32_t assetID;
      uint32_t index = ~0u;
    };

    using UniqueTexture = std::unique_ptr<Texture>;
    using SharedTexture = std::shared_ptr<Texture>;
  } // namespace Rendering
} // namespace NCL
