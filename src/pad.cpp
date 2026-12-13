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
#include <stdexcept>
#include <string>

namespace dh::gst
{

namespace
{

/**
 * @brief "element.pad" for error messages, only the pad name if the pad has no parent element.
 */
std::string describePad(const Pad& pad)
{
  const auto parent{pad.getParentElement()};
  return parent ? parent->getName() + "." + pad.getName() : pad.getName();
}

/**
 * @brief gst_pad_link() and gst_pad_unlink() only log a critical for wrong directions.
 * @throws std::invalid_argument if sourcePad is not a source pad or sinkPad is not a sink pad.
 */
void requireLinkDirections(const Pad& sourcePad, const Pad& sinkPad, const std::string& function)
{
  if (sourcePad.getDirection() != GST_PAD_SRC)
  {
    throw std::invalid_argument(function + ": " + describePad(sourcePad) + " is not a source pad");
  }
  if (sinkPad.getDirection() != GST_PAD_SINK)
  {
    throw std::invalid_argument(function + ": " + describePad(sinkPad) + " is not a sink pad");
  }
}

} // namespace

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

void Pad::link(Pad& sinkPad)
{
  requireLinkDirections(*this, sinkPad, "link");
  const GstPadLinkReturn result{gst_pad_link(getRawGstPad(), sinkPad.getRawGstPad())};
  if (result != GST_PAD_LINK_OK)
  {
    throw std::runtime_error(
      "Failed to link pads " + describePad(*this) + " -> " + describePad(sinkPad) + ": "
      + gst_pad_link_get_name(result)
    );
  }
}

void Pad::unlink(Pad& sinkPad)
{
  requireLinkDirections(*this, sinkPad, "unlink");
  if (!gst_pad_unlink(getRawGstPad(), sinkPad.getRawGstPad()))
  {
    throw std::logic_error(
      "unlink: pads " + describePad(*this) + " and " + describePad(sinkPad)
      + " are not linked with each other"
    );
  }
}

bool Pad::isLinked() const
{
  return gst_pad_is_linked(const_cast<GstPad*>(getRawGstPad()));
}

const GstPad* Pad::getRawGstPad() const
{
  return GST_PAD_CAST(getRawGstObject());
}

GstPad* Pad::getRawGstPad()
{
  return GST_PAD_CAST(getRawGstObject());
}

} // namespace dh::gst
