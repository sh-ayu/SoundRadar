#pragma once

#include "Classifier.h"

#include <string>

namespace sound_radar {

// Short Java-style caption for a captured sound, e.g. "Zombie groans", "Block placed".
std::string captionFor(SoundSource const& source, Category category);

} // namespace sound_radar
