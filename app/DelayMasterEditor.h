#pragma once

#include "DelayMasterProcessor.h"
#include <memory>

std::unique_ptr<juce::AudioProcessorEditor> createDelayMasterEditor (
    DelayMasterProcessor& processor);
