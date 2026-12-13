/* -*- Mode: C++; indent-tabs-mode: nil; c-basic-offset: 2; tab-width: 2 -*- */
/**
 * @file test_pad.cpp
 * @author Sandro Stiller
 * @date 2026-12-13
 */

#include "bin.hpp"
#include "element.hpp"
#include "elementfactory.hpp"
#include "pad.hpp"
#include "pipeline.hpp"

#define BOOST_TEST_MODULE libdhgst_tests
#include "fatalgliblog.hpp"
#include <boost/test/included/unit_test.hpp>
BOOST_TEST_GLOBAL_FIXTURE(FatalGlibWarnings);

#include <gst/gst.h>

#include <stdexcept>
#include <string>

using namespace dh::gst;

namespace
{

// bounded instead of GST_CLOCK_TIME_NONE, so a bug fails the test instead of hanging it
constexpr GstClockTime prerollLimit{5 * GST_SECOND};

int refCount(gpointer object)
{
  return GST_OBJECT_REFCOUNT_VALUE(object);
}

} // namespace

class PadTest
{
public:
  PadTest()
  {
    gst_init(nullptr, nullptr);
  }
};

BOOST_FIXTURE_TEST_CASE(CreateFromSharedPtr, PadTest)
{
  // gst_pad_new: transfer floating
  const GstPadSPtr gstPad{
    makeGstSharedPtr(gst_pad_new("src", GST_PAD_SRC), TransferType::floating)
  };
  BOOST_REQUIRE_EQUAL(refCount(gstPad.get()), 1);

  {
    const auto pad{Pad::create(gstPad)};
    BOOST_CHECK_EQUAL(refCount(gstPad.get()), 2); // the wrapper holds its own reference
    BOOST_CHECK_EQUAL(pad->getGstPad().get(), gstPad.get());
    BOOST_CHECK_EQUAL(pad->getName(), "src");
  }
  BOOST_CHECK_EQUAL(refCount(gstPad.get()), 1);
}

BOOST_FIXTURE_TEST_CASE(CreateFromRawPointer, PadTest)
{
  GstPad* gstPad{gst_pad_new("src", GST_PAD_SRC)}; // floating
  gst_object_ref(gstPad); // keeps the pad alive to check the reference count after the wrappers

  {
    // takes the floating reference
    const auto floatingPad{Pad::create(gstPad, TransferType::floating)};
    BOOST_CHECK(!g_object_is_floating(gstPad));
    BOOST_CHECK_EQUAL(refCount(gstPad), 2);

    // takes its own reference
    const auto otherPad{Pad::create(gstPad, TransferType::none)};
    BOOST_CHECK_EQUAL(refCount(gstPad), 3);

    // takes over the reference passed in
    const auto fullPad{Pad::create(GST_PAD_CAST(gst_object_ref(gstPad)), TransferType::full)};
    BOOST_CHECK_EQUAL(refCount(gstPad), 4);
  }
  BOOST_CHECK_EQUAL(refCount(gstPad), 1);

  gst_object_unref(gstPad);
}

BOOST_FIXTURE_TEST_CASE(CreateThrowsForNullptr, PadTest)
{
  BOOST_CHECK_THROW((void)Pad::create(GstPadSPtr{}), std::runtime_error);
  BOOST_CHECK_THROW((void)Pad::create(nullptr, TransferType::none), std::runtime_error);
}

BOOST_FIXTURE_TEST_CASE(GetDirection, PadTest)
{
  const auto sourcePad{Pad::create(gst_pad_new("src", GST_PAD_SRC), TransferType::floating)};
  const auto sinkPad{Pad::create(gst_pad_new("sink", GST_PAD_SINK), TransferType::floating)};

  BOOST_CHECK_EQUAL(sourcePad->getDirection(), GST_PAD_SRC);
  BOOST_CHECK_EQUAL(sinkPad->getDirection(), GST_PAD_SINK);
}

BOOST_FIXTURE_TEST_CASE(GetCurrentCapsIsNullBeforeNegotiation, PadTest)
{
  const auto source{ElementFactory::makeElement("videotestsrc", "test_source")};
  const auto pad{Pad::create(source->getStaticPad("src"))};

  BOOST_CHECK(!pad->getCurrentCaps());
}

BOOST_FIXTURE_TEST_CASE(GetCurrentCapsAfterPreroll, PadTest)
{
  const auto pipeline{Pipeline::create("test_pipeline")};
  const auto source{ElementFactory::makeElement("videotestsrc", "test_source")};
  const auto sink{ElementFactory::makeElement("fakesink", "test_sink")};
  pipeline->addElement(*source);
  pipeline->addElement(*sink);
  source->link(*sink);
  const auto pad{Pad::create(source->getStaticPad("src"))};

  pipeline->setState(GST_STATE_PAUSED);
  // queryState instead of getState: it does not throw, so the pipeline is always set back to NULL
  const GstState state{pipeline->queryState(prerollLimit).current};
  const GstCapsSPtr caps{pad->getCurrentCaps()};
  pipeline->setState(GST_STATE_NULL);

  BOOST_REQUIRE_EQUAL(state, GST_STATE_PAUSED);
  BOOST_REQUIRE(caps);
  BOOST_CHECK_EQUAL(
    gst_structure_get_name(gst_caps_get_structure(caps.get(), 0)),
    std::string{"video/x-raw"}
  );
}

BOOST_FIXTURE_TEST_CASE(GetPeer, PadTest)
{
  const auto pipeline{Pipeline::create("test_pipeline")};
  const auto source{ElementFactory::makeElement("fakesrc", "test_source")};
  const auto sink{ElementFactory::makeElement("fakesink", "test_sink")};
  pipeline->addElement(*source);
  pipeline->addElement(*sink);
  const auto sourcePad{Pad::create(source->getStaticPad("src"))};
  const GstPadSPtr gstSinkPad{sink->getStaticPad("sink")};

  BOOST_CHECK(!sourcePad->getPeer());

  source->link(*sink);
  const int baseline{refCount(gstSinkPad.get())};
  {
    const auto peer{sourcePad->getPeer()};
    BOOST_REQUIRE(peer);
    BOOST_CHECK_EQUAL(peer->getGstPad().get(), gstSinkPad.get());
    const auto peerOfPeer{peer->getPeer()};
    BOOST_REQUIRE(peerOfPeer);
    BOOST_CHECK_EQUAL(peerOfPeer->getGstPad().get(), sourcePad->getGstPad().get());
  }
  BOOST_CHECK_EQUAL(refCount(gstSinkPad.get()), baseline); // the peer's reference is released
}

BOOST_FIXTURE_TEST_CASE(GetParentElement, PadTest)
{
  const auto source{ElementFactory::makeElement("fakesrc", "test_source")};
  const auto pad{Pad::create(source->getStaticPad("src"))};
  const int baseline{refCount(source->getGstElement().get())};

  {
    const auto parent{pad->getParentElement()};
    BOOST_REQUIRE(parent);
    BOOST_CHECK_EQUAL(parent->getGstElement().get(), source->getGstElement().get());
  }
  BOOST_CHECK_EQUAL(refCount(source->getGstElement().get()), baseline);
}

BOOST_FIXTURE_TEST_CASE(GetParentElementIsNullWithoutElement, PadTest)
{
  const auto pad{Pad::create(gst_pad_new("src", GST_PAD_SRC), TransferType::floating)};

  BOOST_CHECK(!pad->getParentElement());
}

BOOST_FIXTURE_TEST_CASE(GetParentElementIsNullForInternalPadOfGhostPad, PadTest)
{
  const auto bin{Bin::create("test_bin")};
  // gst_ghost_pad_new_no_target: transfer floating
  GstPad* ghostPad{gst_ghost_pad_new_no_target("ghost", GST_PAD_SRC)};
  BOOST_REQUIRE(gst_element_add_pad(bin->getGstElement().get(), ghostPad));
  // gst_proxy_pad_get_internal: transfer full; its parent is the ghost pad, not an element
  const auto internalPad{Pad::create(
    GST_PAD_CAST(gst_proxy_pad_get_internal(GST_PROXY_PAD(ghostPad))),
    TransferType::full
  )};

  BOOST_CHECK(!internalPad->getParentElement());

  const auto ghostParent{Pad::create(ghostPad, TransferType::none)->getParentElement()};
  BOOST_REQUIRE(ghostParent);
  BOOST_CHECK_EQUAL(ghostParent->getGstElement().get(), bin->getGstElement().get());
}
