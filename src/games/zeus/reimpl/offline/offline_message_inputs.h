// The offline comparison's inputs for what an event asks of the city, a message's picture, the goods' trade states and
// the goods a god has promised (event/event_message_fill; offline_inputs.cpp has the table that names them). Every
// input is in the domain.
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// What a function is given.
enum MessageInput {
    kMessageAsks,    // 0x4745e0: this an event, a message content (kBufferArgs); the storages
    kMessageTrade,   // 0x5bad20: a good; the foreign cities
    kMessageGoods,   // 0x4e6780: this a god; the list of goods, the storages
};

void MessageSynthetic(core::reimpl::offline::Feed &f, MessageInput which);
void MessageReal(core::reimpl::offline::Feed &f, MessageInput which);
template <MessageInput W> void MessageSyntheticOf(core::reimpl::offline::Feed &f)
{
    MessageSynthetic(f, W);
}
template <MessageInput W> void MessageRealOf(core::reimpl::offline::Feed &f)
{
    MessageReal(f, W);
}

// The size of a message's content, and what fills one: no word of it is a value 0x4745e0 stores there.
constexpr DWORD kMessageContentBytes = 42;
void MessageContentFill(core::reimpl::offline::Feed &f, DWORD address, DWORD size);

} // namespace zeus::reimpl::offline
