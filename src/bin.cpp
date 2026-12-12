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

#include "bin.hpp"
#include "element.hpp"
#include "sharedptrs.hpp"
#include "signalconnection.hpp"
#include "transfertype.hpp"

#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace dh::gst
{

namespace
{

using GstIteratorUPtr = std::unique_ptr<GstIterator, decltype(&gst_iterator_free)>;

/**
 * @brief Collects the elements of a GstIterator over elements.
 * Starts over if the bin changes during the iteration, as GST_ITERATOR_RESYNC requires.
 * @throws std::runtime_error if the iteration fails.
 */
std::vector<std::shared_ptr<Element>>
collectElements(GstIterator& iterator, const std::string& binName)
{
  std::vector<std::shared_ptr<Element>> elements;
  GValue item G_VALUE_INIT;
  while (true)
  {
    switch (gst_iterator_next(&iterator, &item))
    {
      case GST_ITERATOR_OK:
      {
        // take our own reference, the GValue keeps it only until the next call
        const GstElementSPtr element{
          makeGstSharedPtr(static_cast<GstElement*>(g_value_dup_object(&item)), TransferType::full)
        };
        g_value_reset(&item);
        elements.push_back(Element::create(element));
        break;
      }
      case GST_ITERATOR_RESYNC:
        gst_iterator_resync(&iterator);
        elements.clear();
        break;
      case GST_ITERATOR_DONE:
        g_value_unset(&item);
        return elements;
      case GST_ITERATOR_ERROR:
        g_value_unset(&item);
        throw std::runtime_error("Failed to iterate the elements of bin " + binName);
    }
  }
}

/**
 * @brief Checks the GType argument of the ByInterface functions.
 * @throws std::invalid_argument if type is not an interface type, GStreamer only logs a critical.
 */
void requireInterfaceType(GType type, const std::string& functionName)
{
  if (!G_TYPE_IS_INTERFACE(type))
  {
    // g_type_name returns nullptr e.g. for G_TYPE_INVALID
    const char* typeName{g_type_name(type)};
    const std::string typeDescription{typeName ? typeName : "GType " + std::to_string(type)};
    throw std::invalid_argument(
      functionName + ": " + typeDescription + " is not an interface type"
    );
  }
}

} // namespace

Bin::Bin(const GstBinSPtr& gstBin)
  : Element(GST_ELEMENT_CAST(gstBin.get()), TransferType::none)
{
}

Bin::Bin(GstBin* gstBin, TransferType transferType)
  : Element(GST_ELEMENT_CAST(gstBin), transferType)
{
}

Bin::Bin(const std::string& name)
  : Element(GST_ELEMENT_CAST(gst_bin_new(name.c_str())), TransferType::floating)
{
}

std::shared_ptr<Bin> Bin::create(const GstBinSPtr& gstBin)
{
  std::shared_ptr<Bin> bin(new Bin(gstBin));
  bin->requireType<GstBin>();
  return bin;
}

std::shared_ptr<Bin> Bin::create(GstBin* gstBin, TransferType transferType)
{
  std::shared_ptr<Bin> bin(new Bin(gstBin, transferType));
  bin->requireType<GstBin>();
  return bin;
}

std::shared_ptr<Bin> Bin::create(const std::string& name)
{
  return std::shared_ptr<Bin>(new Bin(name));
}

std::shared_ptr<Bin> Bin::fromDescription(const std::string& description, bool ghostUnlinkedPads)
{
  GError* error{nullptr};

  // Parse the pipeline description and store error if any occurs
  GstElement* gstElement =
    gst_parse_bin_from_description(description.c_str(), ghostUnlinkedPads, &error);

  // Create a smart pointer for the GError if it exists
  const GErrorSPtr errorSPtr(error, GlibDeleter());

  // If parsing fails, throw an exception with the error message
  if (!gstElement)
  {
    std::string errMsg = "Failed to create Bin from description: ";
    errMsg += errorSPtr ? errorSPtr->message : "Unknown error.";
    throw std::runtime_error(errMsg);
  }

  // Return a Bin object created from the parsed pipeline
  return create(GST_BIN_CAST(gstElement), TransferType::floating);
}

GstBinSPtr Bin::getGstBin() const
{
  return makeGstSharedPtr(GST_BIN_CAST(getGstObject().get()), TransferType::none);
}

void Bin::addElement(GstElement& element)
{
  // gst_bin_add: transfer: floating
  // The bin sinks a floating reference, otherwise it takes its own reference.
  if (gst_bin_add(getRawGstBin(), &element) == FALSE)
  {
    throw std::runtime_error("Failed to add element to GstBin.");
  }
}

void Bin::addElement(Element& element)
{
  addElement(*element.getGstElement());
}

std::shared_ptr<Element> Bin::getElementByName(const std::string& name)
{
  // gst_bin_get_by_name: transfer:full, nullable
  GstElement* gstElement = gst_bin_get_by_name(GST_BIN(getRawGstBin()), name.c_str());
  if (!gstElement)
  {
    return nullptr;
  }

  return Element::create(gstElement, TransferType::full);
}

std::shared_ptr<Element> Bin::getElementByNameRecurseUp(const std::string& name)
{
  // gst_bin_get_by_name_recurse_up: transfer:full, nullable

  GstElement* gstElement = gst_bin_get_by_name_recurse_up(GST_BIN(getRawGstBin()), name.c_str());
  if (!gstElement)
  {
    return nullptr;
  }

  return Element::create(gstElement, TransferType::full);
}

std::vector<std::shared_ptr<Element>> Bin::getElements()
{
  // gst_bin_iterate_elements: transfer full
  const GstIteratorUPtr iterator{gst_bin_iterate_elements(getRawGstBin()), &gst_iterator_free};
  return collectElements(*iterator, getName());
}

std::shared_ptr<Element> Bin::getElementByInterface(GType interfaceType)
{
  requireInterfaceType(interfaceType, "getElementByInterface");
  // gst_bin_get_by_interface: transfer full, nullable
  const GstElementSPtr gstElement{
    makeGstSharedPtr(gst_bin_get_by_interface(getRawGstBin(), interfaceType), TransferType::full)
  };
  if (!gstElement)
  {
    return nullptr;
  }
  return Element::create(gstElement);
}

std::vector<std::shared_ptr<Element>> Bin::getAllElementsByInterface(GType interfaceType)
{
  requireInterfaceType(interfaceType, "getAllElementsByInterface");
  // gst_bin_iterate_all_by_interface: transfer full
  const GstIteratorUPtr iterator{
    gst_bin_iterate_all_by_interface(getRawGstBin(), interfaceType),
    &gst_iterator_free
  };
  return collectElements(*iterator, getName());
}

void Bin::removeElement(GstElement& element)
{
  if (gst_bin_remove(getRawGstBin(), &element) == FALSE)
  {
    throw std::runtime_error("Failed to remove element from GstBin.");
  }
}

void Bin::removeElement(Element& element)
{
  removeElement(*element.getGstElement());
}

// Without the debug system, GStreamer has no gst_debug_bin_to_dot_data, and with
// GST_REMOVE_DISABLED also no gst_debug_bin_to_dot_file
#ifdef GST_DISABLE_GST_DEBUG
std::string Bin::getDotData(GstDebugGraphDetails /*details*/)
{
  throw std::runtime_error(
    "Cannot describe bin " + getName() + ": GStreamer was built without its debug system"
  );
}

void Bin::dumpDotFile(const std::string& /*name*/, GstDebugGraphDetails /*details*/)
{
}
#else
std::string Bin::getDotData(GstDebugGraphDetails details)
{
  // gst_debug_bin_to_dot_data: transfer full
  const std::unique_ptr<gchar, decltype(&g_free)> data{
    gst_debug_bin_to_dot_data(getRawGstBin(), details),
    &g_free
  };
  return std::string{data.get()};
}

void Bin::dumpDotFile(const std::string& name, GstDebugGraphDetails details)
{
  gst_debug_bin_to_dot_file(getRawGstBin(), details, name.c_str());
}
#endif

SignalConnection Bin::connectSignalElementAdded(std::function<void(GstElementSPtr)> callback) const
{
  return connectGobjectSignal<GstElementSPtr>("element-added", std::move(callback));
}

const GstBin* Bin::getRawGstBin() const
{
  return GST_BIN_CAST(getRawGstObject());
}

GstBin* Bin::getRawGstBin()
{
  return GST_BIN_CAST(getRawGstObject());
}

} // namespace dh::gst
