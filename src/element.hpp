/* -*- Mode: C++; indent-tabs-mode: nil; c-basic-offset: 2; tab-width: 2 -'- */
/* Copyright (C) 2024 Sandro Stiller <sandro.stiller@dragonhills.de>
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

#ifndef DH_GST_ELEMENT_H
#define DH_GST_ELEMENT_H

// local includes
#include "object.hpp"
#include "sharedptrs.hpp"
#include "transfertype.hpp"

// std
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

// C
#include <gst/gst.h>

namespace dh::gst
{

/**
 * @class Element
 * @brief A wrapper class for GstElement, providing additional functionalities.
 * The destruction of the last reference to the GstElement* will
 * automatically set the state to null by @ref GstObjectDeleter
 */
class Element : public Object
{
protected:
  /**
   * @brief Create a new Element object that wraps a GstElementSPtr.
   * @param gstElement
   */
  explicit Element(const GstElementSPtr& gstElement);

  /**
   * @brief Create a new Element object that wraps a GstElement.
   * @ref makeGstSharedPtr is used to wrap in a internal shared_ptr
   * @param gstElement
   * @param transferType ownership of the passed reference, see TransferType
   */
  Element(GstElement* gstElement, TransferType transferType);

public:
  /**
   * @brief Result of queryState().
   */
  struct StateQuery
  {
    /// SUCCESS, ASYNC (a state change is still pending), NO_PREROLL (live element) or FAILURE (last
    /// change failed)
    GstStateChangeReturn result;
    GstState current; ///< the current state
    GstState pending; ///< the pending state, GST_STATE_VOID_PENDING if no state change is pending
  };

  /**
   * @brief Result of querySeeking().
   */
  struct SeekRange
  {
    bool seekable{false};
    std::int64_t start{-1}; ///< first seekable position, -1 if unknown
    std::int64_t end{-1}; ///< last seekable position, -1 if unknown
  };

  [[nodiscard]] static std::shared_ptr<Element> create(const GstElementSPtr& gstElement);
  [[nodiscard]] static std::shared_ptr<Element>
  create(GstElement* gstElement, TransferType transferType);

  /**
   * @brief get the GstElementSPtr of the Element
   * @return the internal GstElement.
   */
  [[nodiscard]] GstElementSPtr getGstElement() const;

  GstStateChangeReturn setState(GstState newState);

  /**
   * @brief Gets all pads of the GStreamer element.
   * @return A vector of all pads. Each pad is referenced, so it stays valid even if it is removed
   * from the element.
   */
  [[nodiscard]] std::vector<GstPadSPtr> getPads();

  /**
   * @brief Gets all sink pads of the GStreamer element.
   * @return A vector of the sink pads. Each pad is referenced, so it stays valid even if it is
   * removed from the element.
   */
  [[nodiscard]] std::vector<GstPadSPtr> getSinkPads();

  /**
   * @brief Gets all source pads of the GStreamer element.
   * @return A vector of the source pads. Each pad is referenced, so it stays valid even if it is
   * removed from the element.
   */
  [[nodiscard]] std::vector<GstPadSPtr> getSrcPads();

  /**
   * @brief Finds a pad of this element that is compatible with the given pad and caps.
   * May request a new pad from a request pad template.
   * @param pad The pad to find a compatible pad for.
   * @param caps The caps the compatible pad must match. nullptr (default) means any caps.
   * @return The compatible pad, or nullptr if none was found.
   * @throws std::invalid_argument if pad is nullptr.
   */
  [[nodiscard]] GstPadSPtr
  getCompatiblePad(const GstPadSPtr& pad, const GstCapsSPtr& caps = nullptr);

  /**
   * @brief Gets a static (always or sometimes) pad by name.
   * @param name The name of the pad to retrieve.
   * @return The pad, or nullptr if the element has no static pad with that name.
   */
  [[nodiscard]] GstPadSPtr getStaticPad(const std::string& name);

  /**
   * @brief Requests a new pad, e.g. "src_%u" or "src_3" of a tee.
   * Release it with releaseRequestPad() when it is no longer needed.
   * @param name A request pad template name or a concrete pad name.
   * @return The new pad, never nullptr.
   * @throws std::invalid_argument if the element already has a pad with that name.
   * @throws std::runtime_error if the element cannot provide the pad.
   */
  [[nodiscard]] GstPadSPtr requestPad(const std::string& name);

  /**
   * @brief Releases a pad obtained with requestPad().
   * @param pad The pad to release. The element drops its reference, the pad stays valid as long
   * as the caller holds it.
   * @throws std::invalid_argument if pad is nullptr, not a pad of this element, or created from a
   *         template that is not a request template.
   */
  void releaseRequestPad(const GstPadSPtr& pad);

  /**
   * @brief Links this element with another element.
   * @param other The Element to link with.
   * @return Reference to the other Element for chaining: a->link(b).link(c)
   * @throws std::runtime_error if the elements cannot be linked.
   */
  Element& link(Element& other);

  /**
   * @brief Links this element with another element, restricted to the given caps.
   * GStreamer inserts a capsfilter element into the parent bin of this element, so unlink() does
   * not undo the link.
   * @param other The Element to link with.
   * @param caps The caps the link is restricted to.
   * @return Reference to the other Element for chaining.
   * @throws std::invalid_argument if caps is nullptr.
   * @throws std::logic_error if this element is not in a bin, or the elements are not in the same
   *         top-level bin.
   * @throws std::runtime_error if the elements cannot be linked with these caps. A request pad of
   *         either element that GStreamer obtained for the link may stay requested then; release
   *         it with releaseRequestPad().
   */
  Element& linkFiltered(Element& other, const GstCapsSPtr& caps);

  /**
   * @brief Links a pad of this element with a pad of another element.
   * A pad requested through a template name stays with its element after unlinking; release it
   * with releaseRequestPad(). To link any compatible pads, use link().
   * @param srcPadName The name of the source pad of this element. A request pad template name like
   * "src_%u" requests a new pad.
   * @param other The Element to link with.
   * @param sinkPadName The name of the sink pad of the other element, a request pad template name
   * works as for srcPadName.
   * @return Reference to the other Element for chaining.
   * @throws std::logic_error if the elements are not in the same top-level bin. Two elements
   *         without a bin can be linked.
   * @throws std::runtime_error if the pads cannot be linked.
   */
  Element& linkPads(const std::string& srcPadName, Element& other, const std::string& sinkPadName);

  /**
   * @brief Retrieves the factory that was used to create this element.
   * @return the factory name or empty string if element has not been registered (static element).
   */
  [[nodiscard]] std::string getFactoryName() const;

  /**
   * @brief Gets the currently configured clock of the element.
   * This is the clock as was last set.
   * Elements in a pipeline will only have their clock set when the pipeline is in the PLAYING
   * state.
   * @return the clock of the Element or empty ptr
   */
  [[nodiscard]] GstClockSPtr getElementClock() const;

  /**
   * @brief Gets the start time of the element.
   * @return The start time in nanoseconds.
   */
  [[nodiscard]] GstClockTime getStartTime() const;

  /**
   * @brief Gets the current state of the element.
   * By default this does not wait for a pending asynchronous state change.
   * @param timeout How long to wait for a pending state change to complete. 0 (default) returns
   *        immediately. GST_CLOCK_TIME_NONE waits forever: never do that on a streaming thread,
   *        it deadlocks.
   * @return The current state. While an asynchronous state change is pending, this is the state
   *         before the change.
   * @throws std::runtime_error if the last state change failed.
   */
  [[nodiscard]] GstState getState(GstClockTime timeout = 0) const;

  /**
   * @brief Gets the current and pending state and the result of the last state change.
   * @param timeout see getState()
   */
  [[nodiscard]] StateQuery queryState(GstClockTime timeout = 0) const;

  /**
   * @brief Gets the current stream position.
   * @return The position, or std::nullopt if the element cannot answer, e.g. before preroll.
   */
  [[nodiscard]] std::optional<std::int64_t> queryPosition(GstFormat format = GST_FORMAT_TIME) const;

  /**
   * @brief Gets the total stream duration.
   * @return The duration, or std::nullopt if it is unknown, e.g. before preroll or for live and
   *         endless streams.
   */
  [[nodiscard]] std::optional<std::int64_t> queryDuration(GstFormat format = GST_FORMAT_TIME) const;

  /**
   * @brief Asks whether the stream can be seeked in the given format, and in which range.
   * Use it to decide whether to offer seeking before calling seek().
   * @return The seek range, or std::nullopt if the element cannot answer.
   */
  [[nodiscard]] std::optional<SeekRange> querySeeking(GstFormat format = GST_FORMAT_TIME) const;

  /**
   * @brief Seeks to a position.
   * The element must be at least PAUSED. A successful return only means that the seek was
   * accepted: it completes asynchronously. With GST_SEEK_FLAG_FLUSH, an ASYNC_DONE message on the
   * bus signals the end.
   * @param position The new position, in the units of format.
   * @param flags GST_SEEK_FLAG_FLUSH (default) discards the queued data, so the seek takes effect
   *        immediately.
   * @throws std::runtime_error if the seek is not accepted, e.g. because the stream is not
   *         seekable (see querySeeking()) or the element is not PAUSED yet.
   */
  void seek(
    std::int64_t position,
    GstSeekFlags flags = GST_SEEK_FLAG_FLUSH,
    GstFormat format = GST_FORMAT_TIME
  );

  /**
   * @brief Sends an event to the element, e.g. to inject it into a pipeline.
   * The element takes its own reference, so event stays valid for the caller.
   * @throws std::invalid_argument if event is nullptr.
   * @throws std::logic_error if event is an end-of-stream that would deadlock, see
   *         sendEndOfStream().
   * @throws std::runtime_error if the element does not handle the event.
   */
  void sendEvent(const GstEventSPtr& event);

  /**
   * @brief Sends an end-of-stream event.
   * @throws std::logic_error if the element is not live and PAUSED or changing its state: the
   *         call would deadlock. During a state change, only a pipeline with GStreamer >= 1.24
   *         is recognized as live.
   * @throws std::runtime_error if the element does not handle the event.
   */
  void sendEndOfStream();

  /**
   * @brief Unlinks the element from another element.
   * @param other The Element to unlink from.
   */
  void unlink(Element& other);

  /**
   * @brief Synchronizes the state of the element with its parent.
   * @return true if the synchronization was successful, false otherwise.
   * @throws std::runtime_error if element could not be synced
   */
  void syncStateWithParent();

  // signals
  /**
   * @brief This signals that the element will not generate more dynamic pads.
   * Note that this signal will usually be emitted from the context of the streaming thread.
   * Also keep in mind that if you add new elements to the pipeline in the signal handler
   * you will need to set them to the desired target state with gst_element_set_state or
   * gst_element_sync_state_with_parent.
   */
  [[nodiscard]] SignalConnection connectSignalNoMorePads(std::function<void()> callback) const;

  /**
   * @brief a new GstPad has been added to the element.
   * Note that this signal will usually be emitted from the context of the streaming thread.
   * Also keep in mind that if you add new elements to the pipeline in the signal handler
   * you will need to set them to the desired target state with gst_element_set_state or
   * gst_element_sync_state_with_parent.
   */
  [[nodiscard]] SignalConnection
  connectSignalPadAdded(std::function<void(GstPadSPtr)> callback) const;

  /**
   * @brief a GstPad has been removed from the element
   */
  [[nodiscard]] SignalConnection
  connectSignalPadRemoved(std::function<void(GstPadSPtr)> callback) const;

private:
  [[nodiscard]] const GstElement* getRawGstElement() const;
  [[nodiscard]] GstElement* getRawGstElement();
};

} // namespace dh::gst

#endif // DH_GST_ELEMENT_H
