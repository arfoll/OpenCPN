/***************************************************************************
 *   Copyright (C) 2013 by David S. Register                               *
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
 * Implement select.h -- selected route, segment, waypoint, etc. abstraction.
 */

#include <cmath>
#include <algorithm>

#include <wx/list.h>
#include <wx/gdicmn.h>

#include "model/base_platform.h"
#include "model/georef.h"
#include "model/nav_object_database.h"
#include "model/route.h"
#include "model/select.h"
#include "model/track.h"

#include "vector2D.h"

Select *pSelect;
Select *pSelectTC;

Select::Select() {
  pSelectList = new SelectableItemList;
  pixelRadius = g_BasePlatform->GetSelectRadiusPix();
}

Select::~Select() {
  for (SelectItem *si : *pSelectList) delete si;
  pSelectList->clear();
  delete pSelectList;
}

bool Select::IsSelectableRoutePointValid(RoutePoint *pRoutePoint) {
  SelectItem *pFindSel;

  //    Iterate on the select list
  for (SelectItem *pFindSel : *pSelectList) {
    if (pFindSel->m_seltype == SELTYPE_ROUTEPOINT &&
        (RoutePoint *)pFindSel->m_pData1 == pRoutePoint)
      return true;
  }
  return false;
}

bool Select::AddSelectableRoutePoint(float slat, float slon,
                                     RoutePoint *pRoutePointAdd) {
  m_index_dirty = true;
  SelectItem *pSelItem = new SelectItem;
  pSelItem->m_slat = slat;
  pSelItem->m_slon = slon;
  pSelItem->m_seltype = SELTYPE_ROUTEPOINT;
  pSelItem->m_bIsSelected = false;
  pSelItem->m_pData1 = pRoutePointAdd;

  if (pRoutePointAdd->m_bIsInLayer)
    pSelectList->push_back(pSelItem);
  else
    pSelectList->push_front(pSelItem);

  pRoutePointAdd->SetSelectNode(pSelItem);

  return true;
}

bool Select::AddSelectableRouteSegment(float slat1, float slon1, float slat2,
                                       float slon2, RoutePoint *pRoutePointAdd1,
                                       RoutePoint *pRoutePointAdd2,
                                       Route *pRoute) {
  m_index_dirty = true;
  SelectItem *pSelItem = new SelectItem;
  pSelItem->m_slat = slat1;
  pSelItem->m_slon = slon1;
  pSelItem->m_slat2 = slat2;
  pSelItem->m_slon2 = slon2;
  pSelItem->m_seltype = SELTYPE_ROUTESEGMENT;
  pSelItem->m_bIsSelected = false;
  pSelItem->m_pData1 = pRoutePointAdd1;
  pSelItem->m_pData2 = pRoutePointAdd2;
  pSelItem->m_pData3 = pRoute;

  if (pRoute->m_bIsInLayer)
    pSelectList->push_back(pSelItem);
  else
    pSelectList->push_front(pSelItem);

  return true;
}

bool Select::DeleteAllSelectableRouteSegments(Route *pr) {
  m_index_dirty = true;
  auto removed_begin = std::remove_if(
      pSelectList->begin(), pSelectList->end(), [pr](SelectItem *si) {
        bool is_pr = (Route *)si->m_pData3 == pr;
        if (is_pr) delete si;
        return is_pr;
      });
  pSelectList->erase(removed_begin, pSelectList->end());
  return true;
}

bool Select::DeleteAllSelectableRoutePoints(Route *pr) {
  m_index_dirty = true;
  SelectItem *pFindSel;

  //    Iterate on the select list
  auto node = pSelectList->begin();

  while (node != pSelectList->end()) {
    pFindSel = *node;
    if (pFindSel->m_seltype == SELTYPE_ROUTEPOINT) {
      RoutePoint *ps = (RoutePoint *)pFindSel->m_pData1;
      //    inner loop iterates on the route's point list
      bool is_restarted = false;
      for (RoutePoint *prp : *pr->pRoutePointList) {
        if (prp == ps) {
          auto pos =
              std::find(pSelectList->begin(), pSelectList->end(), pFindSel);
          if (pos != pSelectList->end()) pSelectList->erase(pos);
          delete pFindSel;
          prp->SetSelectNode(nullptr);
          node = pSelectList->begin();
          is_restarted = true;
          break;
        }
      }
      if (!is_restarted) ++node;  // FIXME (leamas) proper erase idiom
    } else {
      ++node;
    }
  }
  return true;
}

bool Select::AddAllSelectableRoutePoints(Route *pr) {
  m_index_dirty = true;
  if (pr->pRoutePointList->size()) {
    for (RoutePoint *prp : *pr->pRoutePointList) {
      AddSelectableRoutePoint(prp->m_lat, prp->m_lon, prp);
    }
    return true;
  } else
    return false;
}

bool Select::AddAllSelectableRouteSegments(Route *pr) {
  m_index_dirty = true;
  wxPoint rpt, rptn;
  float slat1, slon1, slat2, slon2;

  if (pr->pRoutePointList->size()) {
    auto it = pr->pRoutePointList->begin();
    RoutePoint *prp0 = *it;
    slat1 = prp0->m_lat;
    slon1 = prp0->m_lon;
    for (++it; it != pr->pRoutePointList->end(); ++it) {
      RoutePoint *prp = *it;
      slat2 = prp->m_lat;
      slon2 = prp->m_lon;

      AddSelectableRouteSegment(slat1, slon1, slat2, slon2, prp0, prp, pr);

      slat1 = slat2;
      slon1 = slon2;
      prp0 = prp;
    }
    return true;
  } else
    return false;
}

bool Select::AddAllSelectableTrackSegments(Track *pr) {
  m_index_dirty = true;
  wxPoint rpt, rptn;
  float slat1, slon1, slat2, slon2;

  if (pr->GetnPoints()) {
    TrackPoint *prp0 = pr->GetPoint(0);
    slat1 = prp0->m_lat;
    slon1 = prp0->m_lon;

    for (int i = 1; i < pr->GetnPoints(); i++) {
      TrackPoint *prp = pr->GetPoint(i);
      slat2 = prp->m_lat;
      slon2 = prp->m_lon;

      AddSelectableTrackSegment(slat1, slon1, slat2, slon2, prp0, prp, pr);

      slat1 = slat2;
      slon1 = slon2;
      prp0 = prp;
    }
    return true;
  } else
    return false;
}

bool Select::UpdateSelectableRouteSegments(RoutePoint *prp) {
  m_index_dirty = true;
  bool ret = false;
  for (SelectItem *pFindSel : *pSelectList) {
    if (pFindSel->m_seltype == SELTYPE_ROUTESEGMENT) {
      if (pFindSel->m_pData1 == prp) {
        pFindSel->m_slat = prp->m_lat;
        pFindSel->m_slon = prp->m_lon;
        ret = true;
      } else if (pFindSel->m_pData2 == prp) {
        pFindSel->m_slat2 = prp->m_lat;
        pFindSel->m_slon2 = prp->m_lon;
        ret = true;
      }
    }
  }

  return ret;
}

namespace {
constexpr double kSelectGridCell = 0.001;  // degrees

inline int64_t SelectCellKey(int x, int y) {
  return (static_cast<int64_t>(static_cast<uint32_t>(x)) << 32) |
         static_cast<uint32_t>(y);
}

inline bool ValidGridCoord(float lat, float lon) {
  return std::isfinite(lat) && std::isfinite(lon) && lat >= -90.0f &&
         lat <= 90.0f && lon >= -360.0f && lon <= 360.0f;
}
}  // namespace

SelectItem *Select::AddSelectablePoint(float slat, float slon,
                                       const void *pdata, int fseltype) {
  SelectItem *pSelItem = new SelectItem;
  if (pSelItem) {
    pSelItem->m_slat = slat;
    pSelItem->m_slon = slon;
    pSelItem->m_seltype = fseltype;
    pSelItem->m_bIsSelected = false;
    pSelItem->m_pData1 = pdata;

    pSelectList->push_back(pSelItem);
    if (fseltype == SELTYPE_AISTARGET && pdata) {
      m_ais_point_map[pdata] = pSelItem;
    }
    if (!m_index_dirty) {
      if (ValidGridCoord(slat, slon)) {
        int cx = static_cast<int>(std::floor(slon / kSelectGridCell));
        int cy = static_cast<int>(std::floor(slat / kSelectGridCell));
        m_point_grid[SelectCellKey(cx, cy)].push_back(pSelItem);
      } else {
        m_large_items.push_back(pSelItem);
      }
    }
  }

  return pSelItem;
}

SelectItem *Select::UpsertSelectablePoint(float slat, float slon,
                                          const void *pdata, int fseltype) {
  if (fseltype == SELTYPE_AISTARGET && pdata) {
    auto it = m_ais_point_map.find(pdata);
    if (it != m_ais_point_map.end() && it->second) {
      SelectItem *item = it->second;
      if (!m_index_dirty) {
        const bool old_ok = ValidGridCoord(item->m_slat, item->m_slon);
        const bool new_ok = ValidGridCoord(slat, slon);
        const int old_cx =
            old_ok ? static_cast<int>(std::floor(item->m_slon / kSelectGridCell))
                   : 0;
        const int old_cy =
            old_ok ? static_cast<int>(std::floor(item->m_slat / kSelectGridCell))
                   : 0;
        const int new_cx =
            new_ok ? static_cast<int>(std::floor(slon / kSelectGridCell)) : 0;
        const int new_cy =
            new_ok ? static_cast<int>(std::floor(slat / kSelectGridCell)) : 0;
        if (old_ok != new_ok || old_cx != new_cx || old_cy != new_cy) {
          if (old_ok) {
            auto git = m_point_grid.find(SelectCellKey(old_cx, old_cy));
            if (git != m_point_grid.end()) {
              auto &vec = git->second;
              auto vit = std::find(vec.begin(), vec.end(), item);
              if (vit != vec.end()) {
                *vit = vec.back();
                vec.pop_back();
              }
            }
          } else {
            auto vit =
                std::find(m_large_items.begin(), m_large_items.end(), item);
            if (vit != m_large_items.end()) {
              *vit = m_large_items.back();
              m_large_items.pop_back();
            }
          }
          if (new_ok) {
            m_point_grid[SelectCellKey(new_cx, new_cy)].push_back(item);
          } else {
            m_large_items.push_back(item);
          }
        }
      }
      item->m_slat = slat;
      item->m_slon = slon;
      return item;
    }
  }
  return AddSelectablePoint(slat, slon, pdata, fseltype);
}

/*
bool Select::DeleteAllPoints( void )
{
    pSelectList->DeleteContents( true );
    pSelectList->Clear();
    return true;
}
*/

bool Select::DeleteSelectablePoint(void *pdata, int SeltypeToDelete) {
  if (!pdata) return false;
  if (SeltypeToDelete == SELTYPE_AISTARGET) {
    m_ais_point_map.erase(pdata);
  }
  m_index_dirty = true;

  auto removed_begin =
      std::remove_if(pSelectList->begin(), pSelectList->end(),
                     [pdata, SeltypeToDelete](SelectItem *si) {
                       bool is_victim = si->m_seltype == SeltypeToDelete &&
                                        si->m_pData1 == pdata;
                       if (is_victim) delete si;
                       if (is_victim && SELTYPE_ROUTEPOINT == SeltypeToDelete) {
                         RoutePoint *prp = (RoutePoint *)pdata;
                         prp->SetSelectNode(NULL);
                       }
                       return is_victim;
                     });
  pSelectList->erase(removed_begin, pSelectList->end());
  return true;
}

bool Select::DeleteAllSelectableTypePoints(int SeltypeToDelete) {
  if (SeltypeToDelete == SELTYPE_AISTARGET) {
    m_ais_point_map.clear();
  }
  m_index_dirty = true;
  auto removed_begin =
      std::remove_if(pSelectList->begin(), pSelectList->end(),
                     [SeltypeToDelete](SelectItem *si) {
                       bool is_match = si->m_seltype == SeltypeToDelete;
                       if (is_match && SELTYPE_ROUTEPOINT == SeltypeToDelete) {
                         RoutePoint *prp = (RoutePoint *)si->m_pData1;
                         prp->SetSelectNode(NULL);
                       }
                       if (is_match) delete si;
                       return is_match;
                     });
  pSelectList->erase(removed_begin, pSelectList->end());

  return true;
}

bool Select::DeleteSelectableRoutePoint(RoutePoint *prp) {
  m_index_dirty = true;
  if (!prp) return false;
  auto *pFindSel = (SelectItem *)prp->GetSelectNode();
  if (pFindSel) {
    auto pos = std::find(pSelectList->begin(), pSelectList->end(), pFindSel);
    if (pos != pSelectList->end()) pSelectList->erase(pos);
    delete pFindSel;
    prp->SetSelectNode(nullptr);
    return true;
  } else {
    return DeleteSelectablePoint(prp, SELTYPE_ROUTEPOINT);
  }
}

bool Select::ModifySelectablePoint(float lat, float lon, void *data,
                                   int SeltypeToModify) {
  m_index_dirty = true;
  SelectItem *pFindSel;

  //    Iterate on the list
  for (SelectItem *pFindSel : *pSelectList) {
    if (pFindSel->m_seltype == SeltypeToModify) {
      if (data == pFindSel->m_pData1) {
        pFindSel->m_slat = lat;
        pFindSel->m_slon = lon;
        return true;
      }
    }
  }
  return false;
}

bool Select::AddSelectableTrackSegment(float slat1, float slon1, float slat2,
                                       float slon2, TrackPoint *pTrackPointAdd1,
                                       TrackPoint *pTrackPointAdd2,
                                       Track *pTrack) {
  m_index_dirty = true;
  SelectItem *pSelItem = new SelectItem;
  pSelItem->m_slat = slat1;
  pSelItem->m_slon = slon1;
  pSelItem->m_slat2 = slat2;
  pSelItem->m_slon2 = slon2;
  pSelItem->m_seltype = SELTYPE_TRACKSEGMENT;
  pSelItem->m_bIsSelected = false;
  pSelItem->m_pData1 = pTrackPointAdd1;
  pSelItem->m_pData2 = pTrackPointAdd2;
  pSelItem->m_pData3 = pTrack;

  if (pTrack->m_bIsInLayer)
    pSelectList->push_back(pSelItem);
  else
    pSelectList->push_front(pSelItem);

  return true;
}

bool Select::DeleteAllSelectableTrackSegments(Track *pt) {
  m_index_dirty = true;
  auto removed_begin = std::remove_if(
      pSelectList->begin(), pSelectList->end(), [pt](SelectItem *si) {
        bool is_victim = si->m_seltype == SELTYPE_TRACKSEGMENT &&
                         (Track *)si->m_pData3 == pt;
        if (is_victim) delete si;
        return is_victim;
      });
  pSelectList->erase(removed_begin, pSelectList->end());
  return true;
}

bool Select::DeletePointSelectableTrackSegments(TrackPoint *pt) {
  m_index_dirty = true;
  auto removed_begin = std::remove_if(
      pSelectList->begin(), pSelectList->end(), [pt](SelectItem *si) {
        bool is_victim = si->m_seltype == SELTYPE_TRACKSEGMENT &&
                         ((TrackPoint *)si->m_pData1 == pt ||
                          (TrackPoint *)si->m_pData2 == pt);
        if (is_victim) delete si;
        return is_victim;
      });
  pSelectList->erase(removed_begin, pSelectList->end());
  return true;
}

bool Select::IsSegmentSelected(float a, float b, float c, float d, float slat,
                               float slon) {
  double adder = 0.;

  // Track segments for some reason can have longitude values > 180.
  // Therefore, we normalize all the lat/lon values here.
  if (a > 90.0) a -= 180.0;
  if (b > 90.0) b -= 180.0;
  if (c > 180.0) c -= 360.0;
  if (d > 180.0) d -= 360.0;
  if (slat > 90.0) slat -= 180.0;
  if (slon > 180.0) slon -= 360.0;

  if ((c * d) < 0.) {
    //    Arrange for points to be increasing longitude, c to d
    double dist, brg;
    DistanceBearingMercator(a, c, b, d, &brg, &dist);
    if (brg < 180.)  // swap points?
    {
      double tmp;
      tmp = c;
      c = d;
      d = tmp;
      tmp = a;
      a = b;
      b = tmp;
    }
    if (d < 0.)  // idl?
    {
      d += 360.;
      if (slon < 0.) adder = 360.;
    }
  }

  //    As a course test, use segment bounding box test
  if ((slat >= (fmin(a, b) - selectRadius)) &&
      (slat <= (fmax(a, b) + selectRadius)) &&
      ((slon + adder) >= (fmin(c, d) - selectRadius)) &&
      ((slon + adder) <= (fmax(c, d) + selectRadius))) {
    //    Use vectors to do hit test....
    vector2D va, vb, vn;

    //    Assuming a Mercator projection
    double ap, cp;
    toSM(a, c, 0., 0., &cp, &ap);
    double bp, dp;
    toSM(b, d, 0., 0., &dp, &bp);
    double slatp, slonp;
    toSM(slat, slon + adder, 0., 0., &slonp, &slatp);

    va.x = slonp - cp;
    va.y = slatp - ap;
    vb.x = dp - cp;
    vb.y = bp - ap;

    double delta = vGetLengthOfNormal(&va, &vb, &vn);
    if (fabs(delta) < (selectRadius * 1852 * 60)) return true;
  }
  return false;
}

void Select::CalcSelectRadius(SelectCtx &ctx) {
  selectRadius = pixelRadius / (ctx.scale * 1852 * 60);
}

void Select::EnsureIndex() {
  if (!m_index_dirty) return;
  m_point_grid.clear();
  m_segment_grid.clear();
  m_large_items.clear();

  const double max_cells_per_item = 64.0;
  for (SelectItem* item : *pSelectList) {
    if (!item) continue;
    bool is_segment = item->m_seltype == SELTYPE_ROUTESEGMENT ||
                      item->m_seltype == SELTYPE_TRACKSEGMENT;
    if (!is_segment) {
      if (std::isfinite(item->m_slat) && std::isfinite(item->m_slon) &&
          item->m_slat >= -90.0 && item->m_slat <= 90.0 &&
          item->m_slon >= -360.0 && item->m_slon <= 360.0) {
        int cx = static_cast<int>(std::floor(item->m_slon / kSelectGridCell));
        int cy = static_cast<int>(std::floor(item->m_slat / kSelectGridCell));
        m_point_grid[SelectCellKey(cx, cy)].push_back(item);
      } else {
        m_large_items.push_back(item);
      }
      continue;
    }

    float lat1 = item->m_slat, lat2 = item->m_slat2;
    float lon1 = item->m_slon, lon2 = item->m_slon2;
    if (!std::isfinite(lat1) || !std::isfinite(lat2) ||
        !std::isfinite(lon1) || !std::isfinite(lon2)) {
      m_large_items.push_back(item);
      continue;
    }
    double minlat = std::min(lat1, lat2), maxlat = std::max(lat1, lat2);
    double minlon = std::min(lon1, lon2), maxlon = std::max(lon1, lon2);
    int minx = static_cast<int>(std::floor(minlon / kSelectGridCell));
    int maxx = static_cast<int>(std::floor(maxlon / kSelectGridCell));
    int miny = static_cast<int>(std::floor(minlat / kSelectGridCell));
    int maxy = static_cast<int>(std::floor(maxlat / kSelectGridCell));
    double nx = maxx - minx + 1.0, ny = maxy - miny + 1.0;
    if (nx * ny > max_cells_per_item) {
      m_large_items.push_back(item);
      continue;
    }
    for (int y = miny; y <= maxy; y++)
      for (int x = minx; x <= maxx; x++)
        m_segment_grid[SelectCellKey(x, y)].push_back(item);
  }
  m_index_dirty = false;
}

void Select::CollectCandidates(float slat, float slon, bool segments) {
  m_candidates.clear();
  if (!std::isfinite(slat) || !std::isfinite(slon)) return;
  const size_t total = pSelectList->size();
  if (total == 0) return;

  const double r = selectRadius;
  int minx = static_cast<int>(std::floor((slon - r) / kSelectGridCell));
  int maxx = static_cast<int>(std::floor((slon + r) / kSelectGridCell));
  int miny = static_cast<int>(std::floor((slat - r) / kSelectGridCell));
  int maxy = static_cast<int>(std::floor((slat + r) / kSelectGridCell));
  double nx = maxx - minx + 1.0, ny = maxy - miny + 1.0;

  // For small lists or zoomed-out radii where probing grid cells would touch
  // more buckets than items exist, a direct linear scan avoids both grid
  // rebuilds and thousands of empty hash lookups.
  if (total < 256 || nx * ny > 16384.0 ||
      nx * ny > static_cast<double>(total)) {
    m_candidates.assign(pSelectList->begin(), pSelectList->end());
    return;
  }

  EnsureIndex();
  if (++m_seen_stamp == 0) {
    for (SelectItem* item : *pSelectList) item->m_seen_stamp = 0;
    m_seen_stamp = 1;
  }

  Grid& grid = segments ? m_segment_grid : m_point_grid;

  auto add_item = [&](SelectItem* item) {
    if (item->m_seen_stamp == m_seen_stamp) return;
    item->m_seen_stamp = m_seen_stamp;
    m_candidates.push_back(item);
  };

  for (int y = miny; y <= maxy; y++)
    for (int x = minx; x <= maxx; x++) {
      auto it = grid.find(SelectCellKey(x, y));
      if (it == grid.end()) continue;
      for (SelectItem* item : it->second) add_item(item);
    }
  for (SelectItem* item : m_large_items) add_item(item);
}

SelectItem *Select::FindSelection(SelectCtx &ctx, float slat, float slon,
                                  int fseltype) {
  float a, b, c, d;
  SelectItem *pFindSel;

  CalcSelectRadius(ctx);
  CollectCandidates(slat, slon,
                    fseltype == SELTYPE_ROUTESEGMENT ||
                        fseltype == SELTYPE_TRACKSEGMENT);

  //    Iterate on spatially indexed candidates
  for (SelectItem *si : m_candidates) {
    pFindSel = si;
    if (pFindSel->m_seltype == fseltype) {
      switch (fseltype) {
        case SELTYPE_ROUTEPOINT:
        case SELTYPE_TIDEPOINT:
        case SELTYPE_CURRENTPOINT:
        case SELTYPE_AISTARGET:
          if ((fabs(slat - pFindSel->m_slat) < selectRadius) &&
              (fabs(slon - pFindSel->m_slon) < selectRadius)) {
            if (fseltype == SELTYPE_ROUTEPOINT) {
              if (((RoutePoint *)pFindSel->m_pData1)
                      ->IsVisibleSelectable(ctx.chart_scale))
                goto find_ok;
            } else {
              goto find_ok;
            }
          }
          break;
        case SELTYPE_ROUTESEGMENT:
        case SELTYPE_TRACKSEGMENT: {
          a = pFindSel->m_slat;
          b = pFindSel->m_slat2;
          c = pFindSel->m_slon;
          d = pFindSel->m_slon2;

          if (IsSegmentSelected(a, b, c, d, slat, slon)) goto find_ok;
          break;
        }
        default:
          break;
      }
    }
  }

  return NULL;
find_ok:
  return pFindSel;
}

bool Select::IsSelectableSegmentSelected(SelectCtx &ctx, float slat, float slon,
                                         SelectItem *pFindSel) {
  bool valid = false;
  for (SelectItem *si : *pSelectList) {
    if (pFindSel == si) {
      valid = true;
      break;
    }
  }

  if (valid == false) {
    // not in the list anymore
    return false;
  }
  CalcSelectRadius(ctx);

  float a = pFindSel->m_slat;
  float b = pFindSel->m_slat2;
  float c = pFindSel->m_slon;
  float d = pFindSel->m_slon2;

  return IsSegmentSelected(a, b, c, d, slat, slon);
}

static bool is_selectable_wp(SelectCtx ctx, RoutePoint *wp) {
  if (ctx.show_nav_objects) return true;

  if (wp->m_bIsActive) return true;

  Route *rte;
  rte = FindRouteContainingWaypoint(wp);
  if (rte && rte->IsActive()) return true;

  return false;
}

SelectableItemList Select::FindSelectionList(SelectCtx &ctx, float slat,
                                             float slon, int fseltype) {
  float a, b, c, d;
  SelectItem *pFindSel;
  SelectableItemList ret_list;

  CalcSelectRadius(ctx);
  CollectCandidates(slat, slon,
                    fseltype == SELTYPE_ROUTESEGMENT ||
                        fseltype == SELTYPE_TRACKSEGMENT);

  //    Iterate on spatially indexed candidates
  for (SelectItem *si : m_candidates) {
    pFindSel = si;
    if (pFindSel->m_seltype == fseltype) {
      switch (fseltype) {
        case SELTYPE_ROUTEPOINT:
          if ((fabs(slat - pFindSel->m_slat) < selectRadius) &&
              (fabs(slon - pFindSel->m_slon) < selectRadius))
            if (is_selectable_wp(ctx, (RoutePoint *)pFindSel->m_pData1))
              if (((RoutePoint *)pFindSel->m_pData1)
                      ->IsVisibleSelectable(ctx.chart_scale))
                ret_list.push_back(pFindSel);
          break;
        case SELTYPE_TIDEPOINT:
        case SELTYPE_CURRENTPOINT:
        case SELTYPE_AISTARGET:
        case SELTYPE_DRAGHANDLE:
          if ((fabs(slat - pFindSel->m_slat) < selectRadius) &&
              (fabs(slon - pFindSel->m_slon) < selectRadius)) {
            if (is_selectable_wp(ctx, (RoutePoint *)pFindSel->m_pData1))
              ret_list.push_back(pFindSel);
          }
          break;
        case SELTYPE_ROUTESEGMENT:
        case SELTYPE_TRACKSEGMENT: {
          a = pFindSel->m_slat;
          b = pFindSel->m_slat2;
          c = pFindSel->m_slon;
          d = pFindSel->m_slon2;

          if (IsSegmentSelected(a, b, c, d, slat, slon)) {
            if (ctx.show_nav_objects ||
                (fseltype == SELTYPE_ROUTESEGMENT &&
                 ((Route *)pFindSel->m_pData3)->m_bRtIsActive)) {
              ret_list.push_back(pFindSel);
            }
          }

          break;
        }
        default:
          break;
      }
    }
  }

  return ret_list;
}
