#pragma once
// tags for system processing
namespace Events {
	struct IsActiveTag {};
	struct NeedsUpdateTag {
            bool dummy = true; 
        };

	struct PuzzleSignalEvent {
		int signalID;
		bool active; 
	};
}

