/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2013 - 2016 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "deskflow/StreamChunker.h"

#include "base/IEventQueue.h"
#include "base/Log.h"
#include "io/IStream.h"

#include <string>

// small enough that a chunk ahead of a mouse move goes out within a few milliseconds
static const size_t g_chunkSize = 64 * 1024;

StreamChunker::StreamChunker(IEventQueue *events, deskflow::IStream *stream) : m_events(events), m_stream(stream)
{
  m_events->addHandler(EventTypes::StreamOutputFlushed, m_stream->getEventTarget(), [this](const auto &) {
    if (m_waitingForFlush) {
      sendNext();
    }
  });
}

StreamChunker::~StreamChunker()
{
  m_events->removeHandler(EventTypes::StreamOutputFlushed, m_stream->getEventTarget());
}

void StreamChunker::sendClipboard(std::string_view data, ClipboardID id, uint32_t sequence)
{
  m_pending.emplace_back(ClipboardChunk::start(id, sequence, std::to_string(data.size())));
  // at least one data chunk, even when empty, as before
  size_t sent = 0;
  do {
    m_pending.emplace_back(ClipboardChunk::data(id, sequence, std::string(data.substr(sent, g_chunkSize))));
    sent += g_chunkSize;
  } while (sent < data.size());
  m_pending.emplace_back(ClipboardChunk::end(id, sequence));

  LOG_DEBUG("sending clipboard size=%zu", data.size());

  if (!m_waitingForFlush) {
    sendNext();
  }
}

void StreamChunker::sendNext()
{
  if (m_pending.empty()) {
    m_waitingForFlush = false;
    return;
  }

  // the flag goes first: a write the socket takes at once may report the flush before send returns
  m_waitingForFlush = true;
  const auto chunk = std::move(m_pending.front());
  m_pending.pop_front();
  ClipboardChunk::send(m_stream, chunk.get());
}
