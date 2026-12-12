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

#ifndef DH_GST_BIN_HPP
#define DH_GST_BIN_HPP

#include "element.hpp"
#include "sharedptrs.hpp"

#include <functional>
#include <string>
#include <vector>

namespace dh::gst
{
class Bin : public Element
{
protected:
  /**
   * @brief Create a new Bin object that wraps a GstBinSPtr.
   * @param gstBin
   */
  explicit Bin(const GstBinSPtr& gstBin);

  /**
   * @brief Create a new Bin object that wraps a GstBin*.
   * @ref makeGstSharedPtr is used to wrap in a internal shared_ptr
   * @param gstBin
   * @param transferType ownership of the passed reference, see TransferType
   */
  Bin(GstBin* gstBin, TransferType transferType);

  /**
   * @brief create an empty Bin with the given name
   * @param name the name of the Bin
   */
  explicit Bin(const std::string& name);

public:
  [[nodiscard]] static std::shared_ptr<Bin> create(const GstBinSPtr& gstBin);
  [[nodiscard]] static std::shared_ptr<Bin> create(GstBin* gstBin, TransferType transferType);
  [[nodiscard]] static std::shared_ptr<Bin> create(const std::string& name);
  /**
   * @brief Creates a Bin object from a pipeline description.
   * @param description The GStreamer pipeline description.
   * @param ghostUnlinkedPads whether to automatically create ghost pads for unlinked source or sink
   *        pads within the bin
   * @return A Bin object created from the description.
   * @throws std::runtime_error if the description is invalid or parsing fails.
   */
  [[nodiscard]] static std::shared_ptr<Bin>
  fromDescription(const std::string& description, bool ghostUnlinkedPads = false);

  /**
   * @brief get the GstBinSPtr of the Bin
   * @return the GstBin.
   */
  [[nodiscard]] GstBinSPtr getGstBin() const;

  /**
   * @brief Adds an element to the bin.
   * @param element The GstElement to add.
   * @throws std::runtime_error if the element cannot be added (e.g. it already has a parent).
   */
  void addElement(GstElement& element);

  /**
   * @brief Adds an element to the bin.
   * @param element The Element to add.
   * @throws std::runtime_error if the element cannot be added (e.g. it already has a parent).
   */
  void addElement(Element& element);

  /**
   * @brief Retrieves an element by its name. This function recurses into child bins.
   * @param name The name of the element.
   * @return The element, or nullptr if the bin has no element with that name.
   */
  [[nodiscard]] std::shared_ptr<Element> getElementByName(const std::string& name);

  /**
   * @brief Retrieves an element by its name. If the element is not found, a recursion is performed
   *        on the parent bin.
   * @param name The name of the element.
   * @return The element, or nullptr if neither this bin nor a parent has an element with that
   *         name.
   */
  [[nodiscard]] std::shared_ptr<Element> getElementByNameRecurseUp(const std::string& name);

  /**
   * @brief Gets the direct children of the bin, without recursing into child bins.
   * @return The children in unspecified order, empty if there are none. Each one is referenced, so
   * it stays valid even if it is removed from the bin.
   * @throws std::runtime_error if the children cannot be iterated.
   */
  [[nodiscard]] std::vector<std::shared_ptr<Element>> getElements();

  /**
   * @brief Finds an element that implements an interface, e.g. GST_TYPE_VIDEO_OVERLAY. This
   * function recurses into child bins, the bin itself is not included.
   * @param interfaceType The GType of the interface.
   * @return One of the matching elements, or nullptr if no element implements the interface.
   * @throws std::invalid_argument if interfaceType is not an interface type.
   */
  [[nodiscard]] std::shared_ptr<Element> getElementByInterface(GType interfaceType);

  /**
   * @brief Finds all elements that implement an interface. This function recurses into child bins,
   * the bin itself is not included.
   * @param interfaceType The GType of the interface.
   * @return The matching elements in unspecified order, empty if there are none.
   * @throws std::invalid_argument if interfaceType is not an interface type.
   * @throws std::runtime_error if the elements cannot be iterated.
   */
  [[nodiscard]] std::vector<std::shared_ptr<Element>>
  getAllElementsByInterface(GType interfaceType);

  /**
   * @brief Removes an element from the bin.
   * @param element The GstElement to remove.
   * @throws std::runtime_error if the element cannot be removed (e.g. it is not in this bin).
   */
  void removeElement(GstElement& element);

  /**
   * @brief Removes an element from the bin.
   * @param element The Element to remove.
   * @throws std::runtime_error if the element cannot be removed (e.g. it is not in this bin).
   */
  void removeElement(Element& element);

  /**
   * @brief Describes the bin and its children as a graph in the dot format of Graphviz, e.g. to
   * debug a pipeline that is built at runtime. Render it with "dot -Tsvg".
   * @param details What the graph shows besides the elements and their links.
   * @return The graph in dot format.
   * @throws std::runtime_error if GStreamer was built without its debug system.
   */
  [[nodiscard]] std::string getDotData(GstDebugGraphDetails details = GST_DEBUG_GRAPH_SHOW_ALL);

  /**
   * @brief Writes getDotData() to "<GST_DEBUG_DUMP_DOT_DIR>/<name>.dot", like the graphs of
   * gst-launch-1.0. The call can stay in production code: it does nothing unless the environment
   * variable GST_DEBUG_DUMP_DOT_DIR was set before gst_init(), or if GStreamer was built without
   * its debug system. Errors are not reported; GStreamer only logs a warning to its debug log.
   * @param name A plain file name without the ".dot" extension; it is appended to the directory
   * unchanged.
   * @param details What the graph shows besides the elements and their links.
   */
  void
  dumpDotFile(const std::string& name, GstDebugGraphDetails details = GST_DEBUG_GRAPH_SHOW_ALL);

  [[nodiscard]] SignalConnection
  connectSignalElementAdded(std::function<void(GstElementSPtr)> callback) const;

  /* TODO: add signals
   * element-removed
   * deep-element-added
   * deep-element-removed
   * do-latency
   */

private:
  [[nodiscard]] const GstBin* getRawGstBin() const;
  [[nodiscard]] GstBin* getRawGstBin();
};

} // namespace dh::gst

#endif // DH_GST_BIN_HPP
