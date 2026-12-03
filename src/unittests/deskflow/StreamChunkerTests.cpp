/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "StreamChunkerTests.h"

#include "base/EventQueue.h"
#include "deskflow/StreamChunker.h"
#include "io/IStream.h"

#include <QTest>

#include <string>
#include <vector>

namespace {

class RecordingStream : public deskflow::IStream
{
public:
  std::vector<std::string> writes;

  void close() override
  {
  }
  uint32_t read(void *, uint32_t) override
  {
    return 0;
  }
  void write(const void *buffer, uint32_t n) override
  {
    writes.emplace_back(static_cast<const char *>(buffer), n);
  }
  void flush() override
  {
  }
  void shutdownInput() override
  {
  }
  void shutdownOutput() override
  {
  }
  void *getEventTarget() const override
  {
    return const_cast<RecordingStream *>(this);
  }
  bool isReady() const override
  {
    return false;
  }
  uint32_t getSize() const override
  {
    return 0;
  }
};

// what the socket does once its output buffer is empty
void flushed(EventQueue &events, const RecordingStream &stream)
{
  events.dispatchEvent(Event(EventTypes::StreamOutputFlushed, stream.getEventTarget()));
}

} // namespace

void StreamChunkerTests::initTestCase()
{
  m_arch.init();
}

void StreamChunkerTests::sendClipboard_sendsNextChunkOnlyAfterFlush()
{
  EventQueue events;
  RecordingStream stream;
  StreamChunker chunker(&events, &stream);

  // 4 data chunks of at most 64 KB
  chunker.sendClipboard(std::string(200 * 1024, 'x'), kClipboardClipboard, 0);
  QCOMPARE(stream.writes.size(), size_t(1));

  // a mouse move sent now goes out right after the first chunk, not behind the whole clipboard
  stream.write("DMMV", 4);
  QCOMPARE(stream.writes.size(), size_t(2));

  for (int i = 0; i < 10; ++i)
    flushed(events, stream);

  // start, 4 data, end, plus the mouse move
  QCOMPARE(stream.writes.size(), size_t(7));
  QCOMPARE(stream.writes[1], std::string("DMMV"));
  for (size_t i = 2; i < 6; ++i)
    QVERIFY(stream.writes[i].size() <= 64 * 1024 + 64);
}

void StreamChunkerTests::sendClipboard_emptyStillSendsOneDataChunk()
{
  EventQueue events;
  RecordingStream stream;
  StreamChunker chunker(&events, &stream);

  chunker.sendClipboard({}, kClipboardClipboard, 0);
  flushed(events, stream);
  flushed(events, stream);
  flushed(events, stream);

  QCOMPARE(stream.writes.size(), size_t(3));
}

QTEST_MAIN(StreamChunkerTests)
