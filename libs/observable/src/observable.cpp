/*************************************************************************
 *
 * Copyright (C) 2022 - 2025 Alec Leamas
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see <https://www.gnu.org/licenses/>.
 **************************************************************************/

/**
 *\file
 *
 * Implement observable.h
 */

#include <algorithm>
#include <mutex>
#include <sstream>
#include <unordered_map>

#include <wx/log.h>

#include "observable.h"

namespace obs {

std::string PtrKey(const void* ptr) {
  std::ostringstream oss;
  oss << ptr;
  return oss.str();
}

/* ListenersByKey implementation. */

ListenersByKey& ListenersByKey::GetInstance(const std::string& key) {
  // Hot path: every message notification looks up its listener list.  Keep a
  // thread-local key -> list pointer cache (pointers to unordered_map nodes are
  // stable across rehash) and only take the global mutex on a cache miss.
  static thread_local std::unordered_map<std::string, ListenersByKey*> cache;
  auto cached = cache.find(key);
  if (cached != cache.end()) return *cached->second;

  static std::unordered_map<std::string, ListenersByKey> instances;
  static std::mutex s_mutex;
  ListenersByKey* ptr = nullptr;
  {
    std::lock_guard<std::mutex> lock(s_mutex);
    auto [it, inserted] = instances.try_emplace(key);
    ptr = &it->second;
  }
  cache.emplace(key, ptr);
  return *ptr;
}

/* Observable implementation. */

using EvPair = std::pair<wxEvtHandler*, wxEventType>;

void Observable::Listen(wxEvtHandler* listener, wxEventType ev_type) {
  std::lock_guard<std::mutex> lock(m_mutex);
  const auto& listeners = m_list.listeners;

  EvPair key_pair(listener, ev_type);
  auto found = std::find(listeners.begin(), listeners.end(), key_pair);
  assert((found == listeners.end()) && "Duplicate listener");
  m_list.listeners.push_back(key_pair);
}

bool Observable::Unlisten(wxEvtHandler* listener, wxEventType ev_type) {
  std::lock_guard<std::mutex> lock(m_mutex);
  auto& listeners = m_list.listeners;

  EvPair key_pair(listener, ev_type);
  auto found = std::find(listeners.begin(), listeners.end(), key_pair);
  if (found == listeners.end()) return false;
  listeners.erase(found);
  return true;
}

bool Observable::HasListeners() const {
  std::lock_guard<std::mutex> lock(m_mutex);
  return !m_list.listeners.empty();
}

void Observable::Notify(const std::shared_ptr<const void>& ptr,
                        const std::string& s, int num, void* client_data) {
  std::lock_guard<std::mutex> lock(m_mutex);
  auto& listeners = m_list.listeners;

  for (const auto& l : listeners) {
    auto evt = new ObservedEvt(l.second);
    evt->SetSharedPtr(ptr);
    evt->SetClientData(client_data);
    evt->SetString(s.c_str());  // Better safe than sorry: force a deep copy
    evt->SetInt(num);
    wxQueueEvent(l.first, evt);
  }
}

void Observable::Notify() { Notify("", nullptr); }
/* ObservableListener implementation. */

}  // namespace obs

void ObservableListener::Listen(const std::string& k, wxEvtHandler* l,
                                wxEventType e) {
  if (!m_key.empty()) Unlisten();
  m_key = k;
  m_listener = l;
  m_ev_type = e;
  Listen();
}

void ObservableListener::Listen() {
  if (!m_key.empty()) {
    assert(m_listener);
    obs::Observable(m_key).Listen(m_listener, m_ev_type);
  }
}

void ObservableListener::Unlisten() {
  if (!m_key.empty()) {
    assert(m_listener);
    obs::Observable(m_key).Unlisten(m_listener, m_ev_type);
    m_key = "";
  }
}
