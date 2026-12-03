/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "TCPSocketTests.h"

#include "arch/ArchException.h"
#include "base/EventQueue.h"
#include "net/NetworkAddress.h"
#include "net/SocketMultiplexer.h"
#include "net/TCPSocket.h"

#include <QTest>

#include <string>

namespace {

using enum IArchNetwork::AddressFamily;
using enum IArchNetwork::SocketType;

// a loopback connection: the accepted end goes to the TCPSocket under test, the client end is read raw
struct Loopback
{
  ArchSocket listener = nullptr;
  ArchSocket client = nullptr;
  ArchSocket accepted = nullptr;

  Loopback(const Loopback &) = delete;
  Loopback &operator=(const Loopback &) = delete;
  Loopback() = default;
  ~Loopback()
  {
    if (client)
      ARCH->closeSocket(client);
    if (listener)
      ARCH->closeSocket(listener);
  }

  bool connect()
  {
    listener = ARCH->newSocket(INet, Stream);
    NetworkAddress addr;
    for (int port = 41000; port < 41200 && !addr.isValid(); ++port) {
      NetworkAddress candidate("127.0.0.1", port);
      candidate.resolve();
      try {
        ARCH->bindSocket(listener, candidate.getAddress());
        addr = candidate;
      } catch (const ArchNetworkException &) {
        // port taken, try the next one
      }
    }
    if (!addr.isValid())
      return false;

    ARCH->listenOnSocket(listener);
    client = ARCH->newSocket(INet, Stream);
    ARCH->connectSocket(client, addr.getAddress());
    for (int i = 0; i < 500 && accepted == nullptr; ++i) {
      accepted = ARCH->acceptSocket(listener, nullptr);
      if (accepted == nullptr)
        Arch::sleep(0.01);
    }
    return accepted != nullptr;
  }

  std::string readFromClient(size_t size) const
  {
    std::string received;
    char buffer[65536];
    const double deadline = Arch::time() + 10.0;
    while (received.size() < size && Arch::time() < deadline) {
      IArchNetwork::PollEntry pe{client, static_cast<unsigned short>(IArchNetwork::PollEventMask::In), 0};
      if (ARCH->pollSocket(&pe, 1, 0.1) > 0) {
        received.append(buffer, ARCH->readSocket(client, buffer, sizeof(buffer)));
      }
    }
    return received;
  }
};

} // namespace

void TCPSocketTests::initTestCase()
{
  m_arch.init();
}

void TCPSocketTests::write_small_arrivesAtPeer()
{
  EventQueue events;
  SocketMultiplexer multiplexer;
  Loopback loopback;
  QVERIFY(loopback.connect());
  TCPSocket socket(&events, &multiplexer, loopback.accepted);

  socket.write("DMMV", 4);

  QCOMPARE(loopback.readFromClient(4), std::string("DMMV"));
}

void TCPSocketTests::write_moreThanSocketBuffer_deliversEverythingAndFlushes()
{
  EventQueue events;
  SocketMultiplexer multiplexer;
  Loopback loopback;
  QVERIFY(loopback.connect());
  TCPSocket socket(&events, &multiplexer, loopback.accepted);

  // far more than the kernel buffer takes at once, so the rest must go through the multiplexer
  std::string data(16 * 1024 * 1024, '\0');
  for (size_t i = 0; i < data.size(); ++i)
    data[i] = static_cast<char>(i % 251);

  socket.write(data.data(), static_cast<uint32_t>(data.size()));
  socket.write("end", 3);

  QVERIFY(loopback.readFromClient(data.size() + 3) == data + "end");
  socket.flush();
}

QTEST_MAIN(TCPSocketTests)
