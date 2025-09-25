/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
PannerAudioProcessor::PannerAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
     : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      #endif
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     #endif
                       ), treeState(*this, nullptr, "PARAMETERS", createParameterLayout()) // *this yaptýðýna bak 
#endif
{
    treeState.addParameterListener("panSlider", this);
    treeState.addParameterListener("panChoice", this);
    treeState.addParameterListener("wideScale", this);
    treeState.addParameterListener("rateChoice", this);
}

PannerAudioProcessor::~PannerAudioProcessor()
{
    treeState.removeParameterListener("panSlider", this);
    treeState.removeParameterListener("panChoice", this);
    treeState.removeParameterListener("wideScale", this);
    treeState.removeParameterListener("rateChoice", this);
}


// PARAMETER LAYOUT
juce::AudioProcessorValueTreeState::ParameterLayout PannerAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    juce::StringArray choices{ "linear", "sine", "square", "auto", "Imager"};
    juce::StringArray rates{ "1", "1/2", "1/4", "1/8", "1/16", "1/32", "1/64" };

    auto pSlider = std::make_unique<juce::AudioParameterFloat>("panSlider", "Pan", -1.0f, 1.0f, 0.0f);
    auto pChoice = std::make_unique<juce::AudioParameterChoice>("panChoice", "Type", choices, static_cast<int>(PanMode::Linear));
    auto pRateChoice = std::make_unique<juce::AudioParameterChoice>("rateChoice", "Rate", rates, static_cast<int>(LfoSyncRate::Whole));
    auto pWideScale = std::make_unique<juce::AudioParameterFloat>("wideScale", "Wide", 0.0f, 1.0f, 0.5f);


    params.push_back(std::move(pSlider));
    params.push_back(std::move(pChoice));
    params.push_back(std::move(pRateChoice));
    params.push_back(std::move(pWideScale));

    return { params.begin(), params.end() };
}


// PARAMETER CHANGED
void PannerAudioProcessor::parameterChanged(const juce::String& parameterID, float newValue)
{
    if (parameterID == "panSlider")
    {
        panValue = newValue + 1.0f;
    }
    if (parameterID == "panChoice")
    {
		currentPanModeIndex = static_cast<int>(newValue);
        DBG(juce::String(panValue));
    }
    if (parameterID == "wideScale")
    {
        wideScale = newValue;
    }
    if (parameterID == "rateChoice")
    {
        //rateIndex = static_cast<int>(newValue);
		currentLfoSyncRateIndex = static_cast<int>(newValue);
    }
}


//==============================================================================
const juce::String PannerAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool PannerAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool PannerAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool PannerAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double PannerAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int PannerAudioProcessor::getNumPrograms()
{
    return 1;   // NB: some hosts don't cope very well if you tell them there are 0 programs,
                // so this should be at least 1, even if you're not really implementing programs.
}

int PannerAudioProcessor::getCurrentProgram()
{
    return 0;
}

void PannerAudioProcessor::setCurrentProgram (int index)
{
}

const juce::String PannerAudioProcessor::getProgramName (int index)
{
    return {};
}

void PannerAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
}

//==============================================================================
void PannerAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // Use this method as the place to do any pre-playback
    // initialisation that you need..
}

void PannerAudioProcessor::releaseResources()
{
    // When playback stops, you can use this as an opportunity to free up any
    // spare memory, etc.
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool PannerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    // This is the place where you check if the layout is supported.
    // In this template code we only support mono or stereo.
    // Some plugin hosts, such as certain GarageBand versions, will only
    // load plugins that support stereo bus layouts.
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    // This checks if the input layout matches the output layout
   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
  #endif
}
#endif

void PannerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels  = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    // BPM ALMA
    auto playHead = getPlayHead();

    double currentDawBpm = 0.0; // DAW'dan alýnan BPM deðerini tutacak deðiþken

    if (playHead != nullptr && playHead->getPosition().hasValue())
    {
        const auto& position = *(playHead->getPosition());

        if (position.getBpm().hasValue())
        {
            currentDawBpm = *(position.getBpm());
        }
        else
        {
            currentDawBpm = 120.0;
        }
    }
    else
    {
        currentDawBpm = 120.0; 
    }


    switch (static_cast<PanMode>(currentPanModeIndex.get()))
    {
    case PanMode::Linear:
        // linear Pan
        leftGain = 2.0f - panValue;
        rightGain = panValue;
        break;
    case PanMode::Sine:
        // sine Pan
        leftGain = std::sin((2.0f - panValue) * juce::MathConstants<float>::halfPi);
        rightGain = std::sin(panValue * juce::MathConstants<float>::halfPi);
        break;
    case PanMode::Square:
        // square Pan
        leftGain = std::sqrt(2.0f - panValue);
        rightGain = std::sqrt(panValue);
        break;
    case PanMode::Auto:
        beatsPerSecond = currentDawBpm / 60.0f;
        switch (static_cast<LfoSyncRate>(currentLfoSyncRateIndex.get()))
        {
        case LfoSyncRate::Whole:
            // 1lik
            currentCalculatedLfoFrequency = beatsPerSecond * 0.25f;
            break;
        case LfoSyncRate::Half:
            // 2lik
            currentCalculatedLfoFrequency = beatsPerSecond * 0.5f;
            break;
        case LfoSyncRate::Quarter:
            // 4lük
            currentCalculatedLfoFrequency = beatsPerSecond;
            break;
        case LfoSyncRate::Eighth:
            // 8'lik
            currentCalculatedLfoFrequency = beatsPerSecond * 2.0f;
            break;
        case LfoSyncRate::Sixteenth:
            // 16'lýk
            currentCalculatedLfoFrequency = beatsPerSecond * 4.0f;
            break;
        case LfoSyncRate::ThirtySecond:
            // 32'lik
            currentCalculatedLfoFrequency = beatsPerSecond * 8.0f;
            break;
        case LfoSyncRate::SixtyFourth:
            // 64'lük
            currentCalculatedLfoFrequency = beatsPerSecond * 16.0f;
            break;
        default:
            break;
        }
        break;
    default:
        break;
    }

    auto* inL = buffer.getReadPointer(0);
    auto* outL = buffer.getWritePointer(0);

    auto* inR = (totalNumOutputChannels > 1) ? buffer.getReadPointer(1) : nullptr;
    auto* outR = (totalNumOutputChannels > 1) ? buffer.getWritePointer(1) : nullptr;

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        if (currentPanModeIndex.get() == static_cast<int>(PanMode::Imager))
        {
			// Imager Pan
            side = wideScale * ((inL[sample] - inR[sample]) * 0.5);
            mid = (1 - wideScale) * ((inR[sample] + inL[sample]) * 0.5);
            newLeft = mid + side;
            newRight = mid - side;

            outL[sample] = newLeft;
            outR[sample] = newRight;
        }
        else if (currentPanModeIndex.get() == static_cast<int>(PanMode::Auto))
        {
            // Auto Pan
            lfoPhase += (currentCalculatedLfoFrequency / 44100.0f);
            lfoPhase = std::fmod(lfoPhase, 1.0f); // 0.0 - 1.0 

            autoPanValue = (std::sin(2.0f * juce::MathConstants<float>::pi * lfoPhase) * 0.5) + 0.5;

            leftGain = std::sqrt(1.0f - autoPanValue);
            rightGain = std::sqrt(autoPanValue);

            outL[sample] *= leftGain;
            outR[sample] *= rightGain;
        }
        else 
        {
			// Auto ve Imager dýþýnda kalan tüm modlar için
            outL[sample] *= leftGain;
            outR[sample] *= rightGain;
        }
    }
}

//==============================================================================
bool PannerAudioProcessor::hasEditor() const
{
    return true; // (change this to false if you choose to not supply an editor)
}

juce::AudioProcessorEditor* PannerAudioProcessor::createEditor()
{
    //return new PannerAudioProcessorEditor (*this);
    return new juce::GenericAudioProcessorEditor(*this);
}

//==============================================================================
void PannerAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // You should use this method to store your parameters in the memory block.
    // You could do that either as raw data, or use the XML or ValueTree classes
    // as intermediaries to make it easy to save and load complex data.
}

void PannerAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // You should use this method to restore your parameters from this memory block,
    // whose contents will have been created by the getStateInformation() call.
}

//==============================================================================
// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PannerAudioProcessor();
}
