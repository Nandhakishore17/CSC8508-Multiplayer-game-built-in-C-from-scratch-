#pragma once
namespace components {
  enum class GeneratorState { Inactive, Active };

  struct GeneratorComponent {
    int outputSignalID = -1; // SignalID(it controls which elements)
    GeneratorState state = GeneratorState::Inactive;

    float interactRange = 3.0f; 
    bool isPowered = false;    
  };
} // namespace components