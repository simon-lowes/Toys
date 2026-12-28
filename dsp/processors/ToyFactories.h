#pragma once

#include "toys/ToyProcessor.h"
#include <memory>

namespace toys::internal {

// Category A — Saturation, Tube Preamps & Dynamics Destruction
std::unique_ptr<ToyProcessor> createGuillotine();
std::unique_ptr<ToyProcessor> createGlowTube();
std::unique_ptr<ToyProcessor> createPocketGlow();
std::unique_ptr<ToyProcessor> createGremlinDeluxe();
std::unique_ptr<ToyProcessor> createGremlin();

// Category B — Echo, Tape, Retro Digital & Granular Delays
std::unique_ptr<ToyProcessor> createEchoKid();
std::unique_ptr<ToyProcessor> createEchoKidJr();
std::unique_ptr<ToyProcessor> createTimeWarp93();
std::unique_ptr<ToyProcessor> createPocketTap();
std::unique_ptr<ToyProcessor> createPrismGrain();

// Category C — Plate & Experimental Spatial Reverbs
std::unique_ptr<ToyProcessor> createUltraPlate();
std::unique_ptr<ToyProcessor> createPocketPlate();
std::unique_ptr<ToyProcessor> createNebulaBlender();

// Category D — Pitch, Vocal Formant & Stereo Widening
std::unique_ptr<ToyProcessor> createAlterKid();
std::unique_ptr<ToyProcessor> createWideShift();
std::unique_ptr<ToyProcessor> createPocketShift();

// Category E — Rhythmic Modulation, Filters, Phasing, Panning & Tremolo
std::unique_ptr<ToyProcessor> createFreakFilter1();
std::unique_ptr<ToyProcessor> createFreakFilter2();
std::unique_ptr<ToyProcessor> createPhaseQueen();
std::unique_ptr<ToyProcessor> createPanBox();
std::unique_ptr<ToyProcessor> createTremoloBox();

// Category F — Broadcast Console EQ
std::unique_ptr<ToyProcessor> createKlangQ();

// Category G — Master Multi-Effect Chaining Rack
std::unique_ptr<ToyProcessor> createToyBoxRack();

} // namespace toys::internal
