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

#ifndef DH_GST_PAD_HPP
#define DH_GST_PAD_HPP

// local includes
#include "object.hpp"
#include "sharedptrs.hpp"
#include "transfertype.hpp"

// std
#include <memory>

// C
#include <gst/gst.h>

namespace dh::gst
{

class Element;

/**
 * @class Pad
 * @brief A wrapper class for GstPad.
 * Each call that returns a Pad creates a new wrapper, so two wrappers of the same GstPad are not
 * equal as shared_ptrs. Compare the getGstPad() pointers instead.
 */
class Pad : public Object
{
protected:
  explicit Pad(const GstPadSPtr& gstPad);
  Pad(GstPad* gstPad, TransferType transferType);

public:
  [[nodiscard]] static std::shared_ptr<Pad> create(const GstPadSPtr& gstPad);
  [[nodiscard]] static std::shared_ptr<Pad> create(GstPad* gstPad, TransferType transferType);

  /**
   * @brief get the GstPadSPtr of the Pad
   * @return the internal GstPad.
   */
  [[nodiscard]] GstPadSPtr getGstPad() const;

  [[nodiscard]] GstPadDirection getDirection() const;

  /**
   * @brief Gets the caps that are currently negotiated on the pad.
   * @return The caps, or nullptr if no caps are negotiated yet.
   */
  [[nodiscard]] GstCapsSPtr getCurrentCaps() const;

  /**
   * @brief Gets the pad this pad is linked with.
   * @return The peer pad, or nullptr if the pad is not linked.
   */
  [[nodiscard]] std::shared_ptr<Pad> getPeer() const;

  /**
   * @brief Gets the element the pad belongs to.
   * @return The element, or nullptr if the pad has no parent element, e.g. a pad that was not
   *         added to an element yet or the internal pad of a ghost pad.
   */
  [[nodiscard]] std::shared_ptr<Element> getParentElement() const;

  /**
   * @brief Links this source pad with a sink pad.
   * @param sinkPad The sink pad to link with.
   * @throws std::invalid_argument if this is not a source pad or sinkPad is not a sink pad.
   * @throws std::runtime_error if GStreamer refuses the link, e.g. because one of the pads is
   *         already linked, the caps are incompatible or the parent elements are not in the same
   *         bin. The message contains the reason.
   */
  void link(Pad& sinkPad);

  /**
   * @brief Unlinks this source pad from a sink pad.
   * @param sinkPad The sink pad this pad is linked with.
   * @throws std::invalid_argument if this is not a source pad or sinkPad is not a sink pad.
   * @throws std::logic_error if the pads are not linked with each other. std::invalid_argument is
   *         a std::logic_error too: catch it first to tell the cases apart.
   */
  void unlink(Pad& sinkPad);

  [[nodiscard]] bool isLinked() const;

private:
  [[nodiscard]] const GstPad* getRawGstPad() const;
  [[nodiscard]] GstPad* getRawGstPad();
};

} // namespace dh::gst

#endif // DH_GST_PAD_HPP
