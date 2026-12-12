/* -*- Mode: C++; indent-tabs-mode: nil; c-basic-offset: 2; tab-width: 2 -*- */
#include "bin.hpp"

#define BOOST_TEST_MODULE libdhgst_tests
#include "fatalgliblog.hpp"
#include <boost/test/included/unit_test.hpp>
BOOST_TEST_GLOBAL_FIXTURE(FatalGlibCriticals);

#include <gst/gst.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <memory>
#include <regex>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

using namespace dh::gst;

constexpr const char* dotDumpDirectoryVariable{"GST_DEBUG_DUMP_DOT_DIR"};

/**
 * @brief Creates a new temporary directory for dumpDotFile().
 */
std::filesystem::path createDotDumpDirectory()
{
  GError* rawError{nullptr};
  gchar* rawPath{g_dir_make_tmp("libdhgst_test_bin-XXXXXX", &rawError)};
  const auto error{makeGlibSharedPtr(rawError, TransferType::full)};
  if (!rawPath)
  {
    throw std::runtime_error(std::string{"g_dir_make_tmp failed: "} + error->message);
  }
  const std::unique_ptr<gchar, decltype(&g_free)> path{rawPath, &g_free};
  return std::filesystem::path{path.get()};
}

/**
 * @brief Points GST_DEBUG_DUMP_DOT_DIR to a temporary directory, removed again at the end.
 * A global fixture, because gst_init reads the variable only once, before the first test case.
 */
class DotDumpDirectory
{
public:
  DotDumpDirectory()
  {
    g_setenv(dotDumpDirectoryVariable, directory.c_str(), TRUE);
  }

  ~DotDumpDirectory()
  {
    // the throwing overload would terminate the test binary from a destructor
    std::error_code error;
    std::filesystem::remove_all(directory, error);
  }

  DotDumpDirectory(const DotDumpDirectory&) = delete;
  DotDumpDirectory& operator=(const DotDumpDirectory&) = delete;
  DotDumpDirectory(DotDumpDirectory&&) = delete;
  DotDumpDirectory& operator=(DotDumpDirectory&&) = delete;

  const std::filesystem::path directory{createDotDumpDirectory()};
};

BOOST_TEST_GLOBAL_FIXTURE(DotDumpDirectory);

/**
 * @brief Test fixture for setting up and tearing down the test environment for Element class.
 */
class BinTest
{
public:
  // Setup before first test case
  BinTest()
  {
    gst_init(nullptr, nullptr); // Initialize GStreamer
  }
};

/**
 * @brief Whether the bin contains an element with the given name.
 * gst_bin_get_by_name returns a new reference, which is released here.
 */
bool binContains(Bin& bin, const std::string& name)
{
  GstElement* element = gst_bin_get_by_name(bin.getGstBin().get(), name.c_str());
  if (!element)
  {
    return false;
  }
  gst_object_unref(element);
  return true;
}

BOOST_FIXTURE_TEST_CASE(CreationAndDestruction, BinTest)
{
  // ctor GstBinSPtr
  auto bin1 =
    Bin::create(makeGstSharedPtr(GST_BIN_CAST(gst_bin_new("bin1")), TransferType::floating));
  BOOST_REQUIRE_EQUAL(
    bin1->getGstBin().use_count(),
    1
  ); // getGstBin creates a new shared_ptr, so the count must be 1
  BOOST_REQUIRE_EQUAL(
    GST_OBJECT_REFCOUNT(bin1->getGstBin().get()),
    2
  ); // getGstBin creates a new shared_ptr, so the GstObject must have increased

  // ctor GstBin*
  auto bin2 =
    Bin::create(makeGstSharedPtr(GST_BIN_CAST(gst_bin_new("bin2")), TransferType::floating));
  BOOST_REQUIRE_EQUAL(
    bin2->getGstBin().use_count(),
    1
  ); // getGstBin creates a new shared_ptr, so the count must be 1
  BOOST_REQUIRE_EQUAL(
    GST_OBJECT_REFCOUNT(bin2->getGstBin().get()),
    2
  ); // getGstBin creates a new shared_ptr, so the GstObject must have increased

  // ctor name
  const std::string bin3Name("bin3");
  auto bin3 = Bin::create(bin3Name);
  BOOST_REQUIRE_EQUAL(bin3->getName(), bin3Name);
}

BOOST_FIXTURE_TEST_CASE(GetNameReturnsCorrectName, BinTest)
{
  auto bin1 = Bin::create("bin1");

  // Check that getName returns the correct name
  BOOST_CHECK_EQUAL(bin1->getName(), "bin1");
}

BOOST_FIXTURE_TEST_CASE(SetState, BinTest)
{
  auto bin1 = Bin::create("bin1");

  BOOST_REQUIRE_EQUAL(bin1->setState(GST_STATE_PLAYING), GST_STATE_CHANGE_SUCCESS);
  BOOST_REQUIRE_EQUAL(bin1->getState(), GST_STATE_PLAYING);

  // the owner must set the bin to NULL before it is destroyed
  BOOST_REQUIRE_EQUAL(bin1->setState(GST_STATE_NULL), GST_STATE_CHANGE_SUCCESS);
}

BOOST_FIXTURE_TEST_CASE(AddAndRemoveGstElement, BinTest)
{
  auto bin1 = Bin::create("bin1");
  auto element1SPtr =
    makeGstSharedPtr(gst_element_factory_make("fakesrc", "element1"), TransferType::floating);

  // add
  BOOST_CHECK_NO_THROW(bin1->addElement(*element1SPtr));
  BOOST_CHECK(binContains(*bin1, GST_ELEMENT_NAME(element1SPtr.get())));

  // remove
  BOOST_CHECK_NO_THROW(bin1->removeElement(*element1SPtr));
  BOOST_CHECK(!binContains(*bin1, GST_ELEMENT_NAME(element1SPtr.get())));
}

BOOST_FIXTURE_TEST_CASE(AddAndRemoveElement, BinTest)
{
  auto bin1 = Bin::create("bin1");
  auto element1 =
    Element::create(gst_element_factory_make("fakesrc", "element1"), TransferType::floating);

  // add
  BOOST_CHECK_NO_THROW(bin1->addElement(*element1));
  BOOST_CHECK(binContains(*bin1, element1->getName()));

  // remove
  BOOST_CHECK_NO_THROW(bin1->removeElement(*element1));
  BOOST_CHECK(!binContains(*bin1, element1->getName()));
}

BOOST_FIXTURE_TEST_CASE(GetElementByName, BinTest)
{
  auto bin1 = Bin::create("bin1");
  auto element1 =
    Element::create(gst_element_factory_make("fakesrc", "element1"), TransferType::floating);

  // find existing
  bin1->addElement(*element1);
  auto element2 = bin1->getElementByName(element1->getName());
  BOOST_REQUIRE(element2);
  BOOST_CHECK_EQUAL(element2->getName(), element1->getName());
  BOOST_CHECK_EQUAL(element2->getGstElement(), element1->getGstElement());

  // find not existing
  BOOST_CHECK(!bin1->getElementByName("DoesNotExist"));
}

BOOST_FIXTURE_TEST_CASE(GetElementByNameRecurseUp, BinTest)
{
  auto bin1 = Bin::create("bin1");
  auto element1 =
    Element::create(gst_element_factory_make("fakesrc", "element1"), TransferType::floating);

  // find existing
  bin1->addElement(*element1);
  auto element2 = bin1->getElementByNameRecurseUp(element1->getName());
  BOOST_REQUIRE(element2);
  BOOST_CHECK_EQUAL(element2->getName(), element1->getName());
  BOOST_CHECK_EQUAL(element2->getGstElement(), element1->getGstElement());

  // find not existing
  BOOST_CHECK(!bin1->getElementByNameRecurseUp("DoesNotExist"));
}

/**
 * @brief The sorted names of the elements, the order of the Bin functions is unspecified.
 */
std::vector<std::string> sortedNames(const std::vector<std::shared_ptr<Element>>& elements)
{
  std::vector<std::string> names;
  names.reserve(elements.size());
  for (const auto& element : elements)
  {
    names.push_back(element->getName());
  }
  std::sort(names.begin(), names.end());
  return names;
}

std::shared_ptr<Element> makeElement(const std::string& factoryName, const std::string& name)
{
  return Element::create(
    gst_element_factory_make(factoryName.c_str(), name.c_str()),
    TransferType::floating
  );
}

BOOST_FIXTURE_TEST_CASE(GetElementsReturnsDirectChildren, BinTest)
{
  const auto bin{Bin::create("bin1")};
  const auto childBin{Bin::create("childBin")};
  const auto source{makeElement("fakesrc", "source")};
  const auto nestedSink{makeElement("fakesink", "nestedSink")};
  childBin->addElement(*nestedSink);
  bin->addElement(*source);
  bin->addElement(*childBin);

  const GstElementSPtr sourceGstElement{source->getGstElement()};
  const auto refCount{
    [&sourceGstElement]() -> int
    {
      return GST_OBJECT_REFCOUNT_VALUE(sourceGstElement.get());
    }
  };
  const int baseline{refCount()};
  {
    const auto elements{bin->getElements()};
    BOOST_CHECK((sortedNames(elements) == std::vector<std::string>{"childBin", "source"}));
    // the returned Element holds its own reference
    BOOST_CHECK_EQUAL(refCount(), baseline + 1);
  }
  BOOST_CHECK_EQUAL(refCount(), baseline); // released again, no leak
}

BOOST_FIXTURE_TEST_CASE(GetElementsOfEmptyBin, BinTest)
{
  const auto bin{Bin::create("bin1")};

  BOOST_CHECK(bin->getElements().empty());
}

BOOST_FIXTURE_TEST_CASE(GetElementByInterfaceRecurses, BinTest)
{
  const auto bin{Bin::create("bin1")};
  const auto childBin{Bin::create("childBin")};
  const auto source{makeElement("fakesrc", "source")};
  const auto nestedSink{makeElement("filesink", "nestedSink")};
  childBin->addElement(*nestedSink);
  bin->addElement(*source);
  bin->addElement(*childBin);

  const auto found{bin->getElementByInterface(GST_TYPE_URI_HANDLER)};
  BOOST_REQUIRE(found);
  BOOST_CHECK_EQUAL(found->getGstElement(), nestedSink->getGstElement());
}

BOOST_FIXTURE_TEST_CASE(GetElementByInterfaceReturnsNullptrIfNoneMatches, BinTest)
{
  const auto bin{Bin::create("bin1")};
  bin->addElement(*makeElement("fakesrc", "source"));

  BOOST_CHECK(!bin->getElementByInterface(GST_TYPE_URI_HANDLER));
}

BOOST_FIXTURE_TEST_CASE(GetAllElementsByInterfaceRecurses, BinTest)
{
  const auto bin{Bin::create("bin1")};
  const auto childBin{Bin::create("childBin")};
  childBin->addElement(*makeElement("filesink", "nestedSink"));
  bin->addElement(*makeElement("filesrc", "source"));
  bin->addElement(*makeElement("fakesink", "sink"));
  bin->addElement(*childBin);

  const auto elements{bin->getAllElementsByInterface(GST_TYPE_URI_HANDLER)};
  BOOST_CHECK((sortedNames(elements) == std::vector<std::string>{"nestedSink", "source"}));
}

BOOST_FIXTURE_TEST_CASE(GetAllElementsByInterfaceReturnsEmptyIfNoneMatches, BinTest)
{
  const auto bin{Bin::create("bin1")};
  bin->addElement(*makeElement("fakesrc", "source"));

  BOOST_CHECK(bin->getAllElementsByInterface(GST_TYPE_URI_HANDLER).empty());
}

BOOST_FIXTURE_TEST_CASE(ByInterfaceRejectsOtherTypes, BinTest)
{
  const auto bin{Bin::create("bin1")};

  BOOST_CHECK_THROW((void)bin->getElementByInterface(GST_TYPE_ELEMENT), std::invalid_argument);
  BOOST_CHECK_THROW((void)bin->getAllElementsByInterface(G_TYPE_INT), std::invalid_argument);
  // g_type_name has no name for it
  BOOST_CHECK_THROW((void)bin->getElementByInterface(G_TYPE_INVALID), std::invalid_argument);
}

BOOST_FIXTURE_TEST_CASE(ByInterfaceExcludesTheBinItself, BinTest)
{
  // every bin implements GstChildProxy
  const auto bin{Bin::create("bin1")};
  const auto childBin{Bin::create("childBin")};
  bin->addElement(*childBin);

  const auto elements{bin->getAllElementsByInterface(GST_TYPE_CHILD_PROXY)};
  BOOST_CHECK((sortedNames(elements) == std::vector<std::string>{"childBin"}));
  const auto found{bin->getElementByInterface(GST_TYPE_CHILD_PROXY)};
  BOOST_REQUIRE(found);
  BOOST_CHECK_EQUAL(found->getGstElement(), childBin->getGstElement());
}

std::string readFile(const std::filesystem::path& path)
{
  std::ifstream file{path, std::ios::binary};
  return std::string{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
}

/**
 * @brief A bin with a fakesrc named "source" linked to a fakesink named "sink".
 */
std::shared_ptr<Bin> makeLinkedBin()
{
  const auto bin{Bin::create("bin1")};
  const auto source{makeElement("fakesrc", "source")};
  const auto sink{makeElement("fakesink", "sink")};
  bin->addElement(*source);
  bin->addElement(*sink);
  source->link(*sink);
  return bin;
}

BOOST_FIXTURE_TEST_CASE(GetDotDataDescribesChildren, BinTest)
{
  const auto bin{makeLinkedBin()};

  const std::string data{bin->getDotData()};
  BOOST_CHECK_EQUAL(data.rfind("digraph", 0), 0);
  // the element labels start with "<type name>\n<element name>\n", the state and more follow
  BOOST_CHECK_NE(data.find(R"(label="GstFakeSrc\nsource\n)"), std::string::npos);
  BOOST_CHECK_NE(data.find(R"(label="GstFakeSink\nsink\n)"), std::string::npos);
  // the link from the src pad of source to the sink pad of sink
  // older GStreamer versions, e.g. 1.20, name the nodes without the "node_" prefix
  const std::regex link{
    R"((node_)?source_\w+_(node_)?src_\w+ -> (node_)?sink_\w+_(node_)?sink_\w+)"
  };
  BOOST_CHECK(std::regex_search(data, link));
}

BOOST_FIXTURE_TEST_CASE(GetDotDataUsesDetails, BinTest)
{
  const auto bin{makeLinkedBin()};

  BOOST_CHECK_NE(
    bin->getDotData(GST_DEBUG_GRAPH_SHOW_MEDIA_TYPE),
    bin->getDotData(GST_DEBUG_GRAPH_SHOW_VERBOSE)
  );
}

BOOST_FIXTURE_TEST_CASE(DumpDotFileWritesToDumpDirectory, BinTest)
{
  const auto bin{makeLinkedBin()};
  const char* dumpDirectory{g_getenv(dotDumpDirectoryVariable)};
  BOOST_REQUIRE(dumpDirectory);
  const std::filesystem::path file{std::filesystem::path{dumpDirectory} / "dump_test.dot"};

  bin->dumpDotFile("dump_test", GST_DEBUG_GRAPH_SHOW_MEDIA_TYPE);
  BOOST_REQUIRE(std::filesystem::exists(file));
  BOOST_CHECK_EQUAL(readFile(file), bin->getDotData(GST_DEBUG_GRAPH_SHOW_MEDIA_TYPE));
}

BOOST_FIXTURE_TEST_CASE(FromDescriptionValidPipeline, BinTest)
{
  const std::string description("fakesrc ! fakesink");
  BOOST_CHECK_NO_THROW({
    std::shared_ptr<dh::gst::Bin> bin = dh::gst::Bin::fromDescription(description, false);
  });
}

BOOST_FIXTURE_TEST_CASE(FromDescriptionGhostUnlinkedPads, BinTest)
{
  const std::string description("fakesrc name=src ! fakesink");
  BOOST_CHECK_NO_THROW({
    std::shared_ptr<dh::gst::Bin> bin = dh::gst::Bin::fromDescription(description, true);
  });
}

BOOST_FIXTURE_TEST_CASE(FromDescriptionInvalidPipelineThrows, BinTest)
{
  const std::string invalidDescription("invalidelement ! fakesink");
  BOOST_CHECK_THROW(
    {
      std::shared_ptr<dh::gst::Bin> bin = dh::gst::Bin::fromDescription(invalidDescription, false);
    },
    std::runtime_error
  );
}
