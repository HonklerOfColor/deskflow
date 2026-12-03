/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2013 - 2016 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "deskflow/ClipboardChunk.h"
#include "deskflow/ClipboardTypes.h"

#include <deque>
#include <memory>
#include <string_view>

class IEventQueue;

namespace deskflow {
class IStream;
}

//! Sends clipboard data in chunks
/*!
Hands the stream one chunk at a time and the next only once the stream has written out
everything before it, so messages sent meanwhile (mouse motion) don't queue behind the
whole clipboard.
*/
class StreamChunker
{
public:
  StreamChunker(IEventQueue *events, deskflow::IStream *stream);
  StreamChunker(StreamChunker const &) = delete;
  StreamChunker &operator=(StreamChunker const &) = delete;
  ~StreamChunker();

  void sendClipboard(std::string_view data, ClipboardID id, uint32_t sequence);

private:
  void sendNext();

  IEventQueue *m_events;
  deskflow::IStream *m_stream;
  std::deque<std::unique_ptr<ClipboardChunk>> m_pending;
  bool m_waitingForFlush = false;
};
