/* -*- Mode: C++; indent-tabs-mode: nil; c-basic-offset: 2; tab-width: 2 -*- */
/* Copyright (C) 2026 Sandro Stiller <sandro.stiller@dragonhills.de>
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * This file is part of Libdhgst <https://dragonhills.de/>.
 *
 * Libdhgst is free software; you can redistribute it and/or modify
 * it under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1 of the License, or
 * (at your option) any later version.
 *
 * Libdhgst is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with Libdhgst. If not, see <http://www.gnu.org/licenses/>.
 */

// local includes
#include "pad.hpp"
#include "element.hpp"
#include "object.hpp"
#include "sharedptrs.hpp"
#include "transfertype.hpp"

// std
#include <memory>

namespace dh::gst
{

Pad::Pad(const GstPadSPtr& gstPad)
  : Object{GST_OBJECT_CAST(gstPad.get()), TransferType::none}
{
}

Pad::Pad(GstPad* gstPad, TransferType transferType)
  : Object{GST_OBJECT_CAST(gstPad), transferType}
{
}

std::shared_ptr<Pad> Pad::create(const GstPadSPtr& gstPad)
{
  std::shared_ptr<Pad> pad{new Pad{gstPad}};
  pad->requireType<GstPad>();
  return pad;
}

std::shared_ptr<Pad> Pad::create(GstPad* gstPad, TransferType transferType)
{
  std::shared_ptr<Pad> pad{new Pad{gstPad, transferType}};
  pad->requireType<GstPad>();
  return pad;
}

GstPadSPtr Pad::getGstPad() const
{
  return makeGstSharedPtr(GST_PAD_CAST(getGstObject().get()), TransferType::none);
}

GstPadDirection Pad::getDirection() const
{
  return gst_pad_get_direction(const_cast<GstPad*>(getRawGstPad()));
}

GstCapsSPtr Pad::getCurrentCaps() const
{
  // gst_pad_get_current_caps: transfer full, nullable
  return makeGstSharedPtr(
    gst_pad_get_current_caps(const_cast<GstPad*>(getRawGstPad())),
    TransferType::full
  );
}

std::shared_ptr<Pad> Pad::getPeer() const
{
  // gst_pad_get_peer: transfer full, nullable
  GstPad* peer{gst_pad_get_peer(const_cast<GstPad*>(getRawGstPad()))};
  if (!peer)
  {
    return nullptr;
  }
  return create(peer, TransferType::full);
}

std::shared_ptr<Element> Pad::getParentElement() const
{
  // gst_pad_get_parent_element: transfer full, nullable
  GstElement* parent{gst_pad_get_parent_element(const_cast<GstPad*>(getRawGstPad()))};
  if (!parent)
  {
    return nullptr;
  }
  return Element::create(parent, TransferType::full);
}

const GstPad* Pad::getRawGstPad() const
{
  return GST_PAD_CAST(getRawGstObject());
}

} // namespace dh::gst
