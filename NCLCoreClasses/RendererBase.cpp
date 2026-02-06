#include "RendererBase.h"

using namespace NCL;
using namespace Rendering;

RendererBase::RendererBase(Window& window, NCL::Scene& scene)
    : hostWindow(window), activeScene(scene) {}
