/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "PacketStreamFilterTests.h"

#include "base/EventQueue.h"
#include "deskflow/PacketStreamFilter.h"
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

} // namespace

void PacketStreamFilterTests::initTestCase()
{
  m_arch.init();
}

void PacketStreamFilterTests::write_sendsLengthAndPayloadInOneWrite()
{
  EventQueue events;
  RecordingStream stream;
  PacketStreamFilter filter(&events, &stream, false);

  filter.write("DMMV", 4);

  QCOMPARE(stream.writes.size(), size_t(1));
  QCOMPARE(stream.writes[0], std::string("\0\0\0\4DMMV", 8));
}

QTEST_MAIN(PacketStreamFilterTests)
