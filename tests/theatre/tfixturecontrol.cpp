#include "system/settings.h"

#include "theatre/fixturecontrol.h"
#include "theatre/fixturetype.h"
#include "theatre/folder.h"
#include "theatre/management.h"
#include "theatre/theatre.h"
#include "theatre/timing.h"

#include "theatre/filters/automasterfilter.h"
#include "theatre/filters/monochromefilter.h"
#include "theatre/filters/rgbfilter.h"

#include <boost/test/unit_test.hpp>

#include <algorithm>
#include <array>
#include <memory>

using namespace glight::theatre;
using glight::system::ObservingPtr;

BOOST_AUTO_TEST_SUITE(fixture_control)

BOOST_AUTO_TEST_CASE(SetValue) {
  const glight::system::Settings settings;
  Management management(settings);
  ObservingPtr<FixtureType> fixture_type =
      management.GetTheatre().AddFixtureTypePtr(StockFixture::Light);
  BOOST_REQUIRE_EQUAL(fixture_type->Modes().size(), 1);
  BOOST_REQUIRE_EQUAL(fixture_type->Modes().front().Functions().size(), 1);
  Fixture &fixture = *management.GetTheatre().AddFixture(fixture_type->Modes().front());
  BOOST_REQUIRE_EQUAL(fixture.Functions().size(), 1);
  fixture.SetChannel(DmxChannel(100, 0));
  ObservingPtr<FixtureControl> control = management.AddFixtureControlPtr(fixture);
  BOOST_REQUIRE_EQUAL(control->NInputs(), 1);
  BOOST_CHECK_EQUAL(fixture.Functions().size(), 1);
  BOOST_CHECK_EQUAL(fixture.Functions().front()->MainChannel().Channel(), 100);
  BOOST_CHECK(!fixture.Functions().front()->FineChannel());
  control->InputValue(0, true) = ControlValue::Zero();
  control->MixInput(0, ControlValue::Max(), 0, true);
  std::vector<unsigned> values(512, 0);
  Timing timing(0.0, 0, 0, 0, 0);
  control->Mix(timing, true);
  control->GetChannelValues(values.data(), 0, true);
  for (size_t i = 0; i != 512; ++i) {
    if (i == 100)
      BOOST_CHECK_EQUAL(values[100], ControlValue::MaxUInt());
    else
      BOOST_CHECK_EQUAL(values[i], 0);
  }
}

BOOST_AUTO_TEST_CASE(Filters) {
  const glight::system::Settings settings;
  Management management(settings);

  {
    ObservingPtr<FixtureType> fixtureType =
        management.GetTheatre().AddFixtureTypePtr(StockFixture::Rgba);
    const FixtureMode &mode = fixtureType->Modes().front();
    Fixture &fixture = *management.GetTheatre().AddFixture(mode);
    ObservingPtr<FixtureControl> control = management.AddFixtureControlPtr(fixture);
    control->AddFilter(std::make_unique<RgbFilter>());
    control->AddFilter(std::make_unique<MonochromeFilter>());
    BOOST_REQUIRE_EQUAL(control->NInputs(), 1);
    BOOST_CHECK(control->InputType(0) == FunctionType::White);
  }
  {
    ObservingPtr<FixtureType> fixtureType =
        management.GetTheatre().AddFixtureTypePtr(StockFixture::Rgba);
    const FixtureMode &mode = fixtureType->Modes().front();
    Fixture &fixture = *management.GetTheatre().AddFixture(mode);
    ObservingPtr<FixtureControl> control = management.AddFixtureControlPtr(fixture);
    control->AddFilter(std::make_unique<AutoMasterFilter>());
    control->AddFilter(std::make_unique<RgbFilter>());
    BOOST_REQUIRE_EQUAL(control->NInputs(), 3);
    BOOST_CHECK(control->InputType(0) == FunctionType::Red);
    BOOST_CHECK(control->InputType(1) == FunctionType::Green);
    BOOST_CHECK(control->InputType(2) == FunctionType::Blue);
  }
}

BOOST_AUTO_TEST_CASE(DuplicatedSourceMapsChannelsAndExpiresSafely) {
  const glight::system::Settings settings;
  Management management(settings);
  ObservingPtr<FixtureType> fixture_type =
      management.GetTheatre().AddFixtureTypePtr(StockFixture::Rgb);
  management.RootFolder().Add(fixture_type);
  const FixtureMode &mode = fixture_type->Modes()[2];
  Fixture &source_fixture = *management.GetTheatre().AddFixture(mode);
  Fixture &destination_fixture = *management.GetTheatre().AddFixture(mode);
  source_fixture.SetChannel(DmxChannel(510, 1));
  destination_fixture.SetChannel(DmxChannel(100, 0));
  ObservingPtr<FixtureControl> source =
      management.AddFixtureControlPtr(source_fixture, management.RootFolder());
  ObservingPtr<FixtureControl> destination =
      management.AddFixtureControlPtr(destination_fixture, management.RootFolder());
  BOOST_REQUIRE(destination->SetDuplicatedSource(source));

  for (size_t i = 0; i != source->NInputs(); ++i) {
    source->InputValue(i, true) = ControlValue::FromRatio((i + 1) / 4.0);
  }
  Timing timing(0.0, 0, 0, 0, 0);
  source->Mix(timing, true);

  std::array<unsigned, 512> source_values{};
  source->GetChannelValues(source_values.data(), 1, true);
  std::array<unsigned, 512> destination_values{};
  destination->GetChannelValues(destination_values.data(), 0, true);
  const std::vector<unsigned> source_channels = source_fixture.GetChannels();
  const std::vector<unsigned> destination_channels = destination_fixture.GetChannels();
  for (size_t i = 0; i != source_channels.size(); ++i) {
    BOOST_CHECK_EQUAL(destination_values[destination_channels[i]],
                      source_values[source_channels[i]]);
  }
  BOOST_CHECK_EQUAL(destination_values[510], 0);
  BOOST_CHECK_EQUAL(destination_values[0], 0);

  std::array<unsigned, 512> wrong_universe_values{};
  destination->GetChannelValues(wrong_universe_values.data(), 1, true);
  BOOST_CHECK_EQUAL(std::count_if(wrong_universe_values.begin(), wrong_universe_values.end(),
                                  [](unsigned value) { return value != 0; }),
                    0);

  management.RemoveFixture(source_fixture);
  BOOST_CHECK(destination->DuplicatedSource() == nullptr);
  Fixture &incompatible_fixture =
      *management.GetTheatre().AddFixture(fixture_type->Modes().front());
  ObservingPtr<FixtureControl> incompatible = management.AddFixtureControlPtr(incompatible_fixture);
  BOOST_CHECK(!destination->SetDuplicatedSource(incompatible));
}

BOOST_AUTO_TEST_CASE(DuplicatedSourceChainsRejectCycles) {
  const glight::system::Settings settings;
  Management management(settings);
  ObservingPtr<FixtureType> type = management.GetTheatre().AddFixtureTypePtr(StockFixture::Light);
  const FixtureMode &mode = type->Modes().front();
  Fixture &a_fixture = *management.GetTheatre().AddFixture(mode);
  Fixture &b_fixture = *management.GetTheatre().AddFixture(mode);
  Fixture &c_fixture = *management.GetTheatre().AddFixture(mode);
  a_fixture.SetChannel(DmxChannel(1, 0));
  b_fixture.SetChannel(DmxChannel(2, 1));
  c_fixture.SetChannel(DmxChannel(3, 2));
  auto a = management.AddFixtureControlPtr(a_fixture);
  auto b = management.AddFixtureControlPtr(b_fixture);
  auto c = management.AddFixtureControlPtr(c_fixture);
  BOOST_REQUIRE(a->SetDuplicatedSource(b));
  BOOST_REQUIRE(b->SetDuplicatedSource(c));
  BOOST_CHECK(!c->SetDuplicatedSource(a));
  BOOST_CHECK(!a->SetDuplicatedSource(a));
  BOOST_CHECK(a->DuplicatedSource() == b.Get());

  c->InputValue(0, true) = ControlValue::Max();
  Timing timing(0.0, 0, 0, 0, 0);
  c->Mix(timing, true);
  std::array<unsigned, 512> values{};
  a->GetChannelValues(values.data(), 0, true);
  BOOST_CHECK_EQUAL(values[1], ControlValue::MaxUInt());

  BOOST_CHECK(a->SetDuplicatedSource({}));
  BOOST_CHECK(a->DuplicatedSource() == nullptr);
  BOOST_CHECK(c->SetDuplicatedSource(a));
}

BOOST_AUTO_TEST_SUITE_END()
