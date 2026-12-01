#include "Sends.h"

namespace hforge
{
namespace
{
    void checkBus (int bus)
    {
        if (bus < 0 || bus >= sendBusCount)
            throw std::runtime_error ("There's no send bus " + std::to_string (bus));
    }

    te::AuxSendPlugin* sendTo (te::AudioTrack& track, int bus)
    {
        for (auto plugin : track.pluginList)
            if (auto send = dynamic_cast<te::AuxSendPlugin*> (plugin); send != nullptr && send->getBusNumber() == bus)
                return send;

        return nullptr;
    }

    te::AuxReturnPlugin* returnOf (te::AudioTrack& track)
    {
        for (auto plugin : track.pluginList)
            if (auto found = dynamic_cast<te::AuxReturnPlugin*> (plugin))
                return found;

        return nullptr;
    }
}

juce::String sendBusName (int bus)
{
    checkBus (bus);
    return bus == 0 ? "Reverb" : "Delay";
}

juce::String sendBusEffect (int bus)
{
    checkBus (bus);
    return bus == 0 ? te::ReverbPlugin::xmlTypeName : te::DelayPlugin::xmlTypeName;
}

te::AudioTrack* returnTrack (te::Edit& edit, int bus)
{
    checkBus (bus);

    for (auto track : te::getAudioTracks (edit))
        if (auto found = returnOf (*track); found != nullptr && found->busNumber == bus)
            return track;

    return nullptr;
}

bool isReturn (te::AudioTrack& track)
{
    return returnOf (track) != nullptr;
}

float sendAmount (te::AudioTrack& track, int bus)
{
    checkBus (bus);
    auto send = sendTo (track, bus);
    return send == nullptr || send->isMute() ? 0.0f : juce::Decibels::decibelsToGain (send->getGainDb());
}

void setSendAmount (te::AudioTrack& track, int bus, float amount)
{
    checkBus (bus);

    if (isReturn (track))
        throw std::runtime_error ("A bus can't send to a bus");

    auto send = sendTo (track, bus);

    if (send == nullptr)
    {
        auto plugin = track.edit.getPluginCache().createNewPlugin (te::AuxSendPlugin::xmlTypeName, {});

        if (plugin == nullptr)
            throw std::runtime_error ("Couldn't make the send");

        track.pluginList.insertPlugin (plugin, -1, nullptr);     // at the end, after the volume, so muting the track mutes its send
        send = dynamic_cast<te::AuxSendPlugin*> (plugin.get());
        send->busNumber = bus;
    }

    amount = juce::jlimit (0.0f, 1.0f, amount);
    send->setMute (amount <= 0.0f);

    if (amount > 0.0f)
        send->setGainDb (juce::Decibels::gainToDecibels (amount));
}
}
