#pragma once

// The enum types a map object field can have, written once. IReflector (EditorMapObjects.hpp) has
// a Visit() for each; the editor's property tree makes a combo box row for each. Add a type here
// and both follow. Only names the types (it includes nothing, the user of the macro has the
// types in scope), so it is cheap to include.
//
// ReliveTypes is not in the list: it is the object's own type, shown read-only, so every user
// handles it by hand.
#define RELIVE_EDITOR_ENUM_FIELD_TYPES(X) \
    X(relive::reliveScale) \
    X(relive::Path_Mudokon::Mud_TLV_Emotion) \
    X(relive::Path_BirdPortal::PortalSide) \
    X(relive::Path_FlyingSlig::SpawnDelayStates) \
    X(relive::Path_Slig::DeathMode) \
    X(relive::Path_Slig::StartState) \
    X(relive::reliveXDirection) \
    X(relive::reliveSwitchOp) \
    X(eLineTypes) \
    X(EReliveLevelIds) \
    X(relive::reliveScreenChangeEffects) \
    X(relive::Path_ElectricWall::ElectricWallStartState) \
    X(relive::Path_Mudokon::MudJobs) \
    X(relive::Path_BirdPortal::PortalType) \
    X(relive::Path_Door::DoorStates) \
    X(relive::Path_Door::DoorTypes) \
    X(relive::Path_Lever::LeverSoundType) \
    X(relive::Path_Lever::LeverSoundDirection) \
    X(relive::Path_Hoist::Type) \
    X(relive::Path_Hoist::GrabDirection) \
    X(relive::Path_BoomMachine::PipeSide) \
    X(relive::Path_EnemyStopper::StopDirection) \
    X(relive::Path_UXB::StartState) \
    X(relive::Path_Edge::GrabDirection) \
    X(relive::Path_ShadowZone::Scale) \
    X(relive::Path_MusicTrigger::MusicTriggerMusicType) \
    X(relive::Path_MusicTrigger::TriggeredBy) \
    X(relive::Path_InvisibleSwitch::InvisibleSwitchScale) \
    X(relive::Path_GasEmitter::GasColour) \
    X(relive::Path_BackgroundAnimation::BgAnimSounds) \
    X(relive::Path_BackgroundAnimation::Layer) \
    X(relive::TBlendModes) \
    X(relive::Path_LiftPoint::LiftPointStopType) \
    X(relive::Path_PullRingRope::PullRingSwitchSound) \
    X(relive::Path_PullRingRope::PullRingSoundDirection) \
    X(relive::Path_ContinuePoint::Scale) \
    X(relive::Path_ContinuePoint::spawnDirection) \
    X(relive::Path_WheelSyncer::OutputRequirement) \
    X(relive::Path_Drill::DrillBehavior) \
    X(relive::Path_Drill::DrillDirection) \
    X(relive::Path_TrapDoor::StartState) \
    X(relive::Path_LiftMover::YDirection) \
    X(relive::Path_MotionDetector::InitialMoveDirection) \
    X(relive::Path_DoorFlame::Colour) \
    X(relive::Path_CrawlingSlig::StartState) \
    X(relive::Path_CrawlingSlig::CrawlDirection) \
    X(relive::Path_CrawlingSligButton::ButtonSounds) \
    X(relive::Path_Glukkon::GlukkonTypes) \
    X(relive::Path_Glukkon::Facing) \
    X(relive::Path_Glukkon::SpawnType) \
    X(relive::Path_Glukkon::Behavior) \
    X(relive::Path_FootSwitch::FootSwitchTriggerBy) \
    X(relive::Path_SlogSpawner::StartDirection) \
    X(relive::Path_Scrab::ScrabPatrolType) \
    X(relive::Path_ScrabSpawner::SpawnDirection) \
    X(relive::Path_Paramite::EntranceType) \
    X(relive::Path_BellsongStone::BellsongTypes) \
    X(relive::Path_LightEffect::Type) \
    X(relive::Path_RingMudokon::MustFaceMud) \
    X(relive::Path_MeatSaw::Type) \
    X(relive::Path_MeatSaw::StartState) \
    X(relive::Path_LiftMudokon::Direction) \
    X(relive::Path_BeeSwarmHole::MovementType) \
    X(relive::Path_ZBall::StartPos) \
    X(relive::Path_ZBall::Speed)
