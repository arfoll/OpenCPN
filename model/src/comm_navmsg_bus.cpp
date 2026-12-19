/**************************************************************************
 *   Copyright (C) 2022 by David Register                                  *
 *   Copyright (C) 2022 Alec Leamas                                        *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, see <https://www.gnu.org/licenses/>. *
 **************************************************************************/

/**
 * \file
 *
 * Implement comm_navmsg_bus.h i. e., NavMsgBus.
 */

#include "model/comm_navmsg_bus.h"

void NavMsgBus::Notify(std::shared_ptr<const NavMsg> msg) {
  if (!msg) return;
  // Avoid constructing the combined "bus::key" string on the hot path.
  std::string subkey = msg->GetKey();
  if (RegisterMessage(msg->bus, subkey))
    // Leave some time for listeners to register before message is sent.
    CallAfter([msg] { obs::Observable(*msg).Notify(msg); });
  else
    obs::Observable(std::move(subkey)).Notify(msg);
}

bool NavMsgBus::RegisterMessage(NavAddr::Bus bus, const std::string& key) {
  std::lock_guard lock(m_mutex);
  auto& keys = m_active_keys[static_cast<size_t>(bus) & 7];
  auto rv = keys.insert(key);
  if (rv.second) {
    m_active_messages.insert(NavAddr::BusToString(bus) + "::" + key);
    new_msg_event.Notify();
  }
  return rv.second;
}

bool NavMsgBus::RegisterKey(const std::string& key) {
  std::lock_guard lock(m_mutex);
  auto rv = m_active_messages.insert(key);
  auto pos = key.find("::");
  if (pos != std::string::npos) {
    auto bus = NavMsg::GetBusByKey(key);
    auto& keys = m_active_keys[static_cast<size_t>(bus) & 7];
    keys.insert(key.substr(pos + 2));
  }
  if (rv.second) new_msg_event.Notify();
  return rv.second;
}

NavMsgBus& NavMsgBus::GetInstance() {
  static NavMsgBus instance;
  return instance;
}

/** Handle changes in driver list. */
void NavMsgBus::Notify(AbstractCommDriver const&) {}
