#pragma once
#define NOMINMAX
#include "pose_limits.h"
#define XR_USE_PLATFORM_WIN32
#define XR_USE_GRAPHICS_API_D3D11
#define XR_NO_PROTOTYPES
#include <d3d11.h>
#include <d3d9.h>
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include <windows.h>
void note(const char *format, ...);
bool startXR(UINT width, UINT height);
bool headsetRetryDue();
bool beginXR();
void finishXR(IDirect3DDevice9 *device, unsigned sceneDraws);
void releaseCapture();
void closeXR();
extern XrView eyes[2];
extern XrVector3f origin;
extern float originYaw;
extern bool simulationSession;
void toggleCamera();
void updateInteractionView(bool eligible,bool held,ULONGLONG now);
void recenterOnNextPose();
struct HandSample {
  XrSpaceLocation grip{XR_TYPE_SPACE_LOCATION};
  XrHandJointLocationEXT joints[XR_HAND_JOINT_COUNT_EXT]{};
  bool jointsActive = false, opticalJoints = false; float trigger=0, squeeze=0;
};
extern HandSample hands[2];


extern float bladeExtension[2];
void bladeFrame(bool active,uintptr_t owner);
void bladePresent(int side);
bool requestNativePunch(int side);

extern int swordHand;
void swordPresent(bool isShort);
bool swordWithinReach(int side);
bool pickupReserved(int side);
bool dropSword();
void resetSwordProp();
extern bool swordDropped;
bool firstPersonView();
#ifdef AC2VR_CONTACT_TRIAL
bool contactPoseActive();
bool contactYawActive();
#endif
float followYaw(bool manual);
bool grabbingCharacter(int side);
bool codexOpen();
bool confirmBladeContact();
bool shopRequested();
bool showNativeInfo();
bool shopVisible();
int codexSupportingHand();
void codexToggle();
void codexControls(XrVector2f stick,bool neutral);
bool touchingCharacter(int side);
bool touchingWeaponTarget();
bool swordAcrossChest();
bool usingClimbPose();
void beginClimbPull();
bool pistolAiming();
bool wristPistolEquipped();
bool chestWheelOpen();
bool automaticWheel();
int trackedHip(int side,bool releasing);
bool handAtChest(int side);
enum class WheelItem { None, Blades, Pistol, Sword, ShortSword, Knives, Fists, Money, Smoke, Medicine, Poison };
void wheelHighlight(int sector);
void equipWheelItem(WheelItem item,int hand,bool both);
extern WheelItem heldItem;
extern int itemHand;
extern bool shortSword;
bool handClimbing(int side);
bool gunTargetInSights();

extern UINT eyeSourceWidth,eyeSourceHeight;
extern IDirect3DSurface9 *sceneOutput;

extern bool crouchHeld, fistsSelected;
extern float floorEyeHeight;
bool calibrating();
bool fistClosed(int side);
void meleeFeedback(int side,bool unarmed);
void resetBodyPose();

bool climbHeld(int side);
void contactPulse(int side,float strength,int ms,const char *reason);
