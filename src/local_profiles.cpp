// puzzlefighter - local profiles for players 2 to 4
//
// Local versus expects every player who joins to have a signed-in profile, as
// on the console. The game keeps a controller index for each side of the
// board, and when it is told that sign-ins changed it treats a controller on
// either side without a profile as a profile that signed out. The ReXGlue SDK
// this project pins signs in player 1 only and answers "no such user" for
// players 2 to 4, so a second controller cannot join.
//
// Here, once a controller has been connected in slot 2, 3 or 4, that slot
// counts as a signed-in local profile named "Player N" for the rest of the
// session, the way a console profile stays signed in while its controller is
// off. Calls for player 1, and for slots that never had a controller, go to the
// SDK unchanged, so single-player behaves exactly as before.
//
// Like title_exit.cpp, these definitions take the place of the SDK's exports of
// the same names (a definition linked into the executable wins), so this works
// with a prebuilt SDK.

#include <atomic>
#include <cstdint>
#include <cstring>
#include <string>

#include <rex/hook.h>
#include <rex/input/input_system.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xam/user_profile.h>
#include <rex/system/xio.h>
#include <rex/types.h>

namespace rex::kernel::xam {
// Same layout and name as the SDK's (xam_user.cpp), so the export below links.
struct X_USER_SIGNIN_INFO {
  rex::be<uint64_t> xuid;
  rex::be<uint32_t> unk08;
  rex::be<uint32_t> signin_state;
  rex::be<uint32_t> unk10;
  rex::be<uint32_t> unk14;
  char name[16];
};
static_assert(sizeof(X_USER_SIGNIN_INFO) == 40);

// Exported by librexruntime, not declared in the installed headers.
u32 XamUserGetSigninState_entry(u32 user_index);
i32 XamUserGetSigninInfo_entry(u32 user_index, u32 flags, ppc_ptr_t<X_USER_SIGNIN_INFO> info);
i32 XamUserGetXUID_entry(u32 user_index, u32 type_mask, mapped_u64 xuid_ptr);
u32 XamUserGetName_entry(u32 user_index, mapped_string buffer, u32 buffer_len);
u32 XamUserCheckPrivilege_entry(u32 user_index, u32 mask, mapped_u32 out_value);
u32 XamUserAreUsersFriends_entry(u32 user_index, u32 unk1, u32 unk2, mapped_u32 out_value,
                                 u32 overlapped_ptr);
u32 XamUserReadProfileSettings_entry(u32 title_id, u32 user_index, u32 xuid_count,
                                     mapped_u64 xuids, u32 setting_count, mapped_u32 setting_ids,
                                     mapped_u32 buffer_size_ptr, mapped_void buffer_ptr,
                                     ppc_ptr_t<rex::system::XAM_OVERLAPPED> overlapped);
}  // namespace rex::kernel::xam

namespace {

namespace xam = rex::kernel::xam;

constexpr uint32_t kMaxUsers = 4;
constexpr uint32_t kSignedInLocally = 1;
constexpr uint32_t kSuccess = 0;
constexpr uint32_t kInvalidArg = 0x80070057;  // X_E_INVALIDARG

std::atomic<uint32_t> g_extra_signed_in{0};  // bit N: slot N has had a controller

// True for players 2 to 4 once a controller has been connected in their slot.
bool IsExtraLocalProfile(uint32_t user_index) {
  if (user_index == 0 || user_index >= kMaxUsers) {
    return false;
  }
  const uint32_t bit = 1u << user_index;
  if (g_extra_signed_in.load(std::memory_order_relaxed) & bit) {
    return true;
  }
  auto* kernel_state = REX_KERNEL_STATE();
  if (!kernel_state || !kernel_state->emulator()) {
    return false;
  }
  // The game polls every slot each frame, which keeps this up to date.
  auto* input = static_cast<rex::input::InputSystem*>(kernel_state->emulator()->input_system());
  if (!input || !input->GetConnectedUsers().test(user_index)) {
    return false;
  }
  if (!(g_extra_signed_in.fetch_or(bit) & bit)) {
    REXLOG_INFO("Signed in a local profile for player {} (controller connected).",
                user_index + 1);
  }
  return true;
}

uint64_t ExtraXuid(uint32_t user_index) {
  // Distinct from player 1's, so the game does not see one profile twice.
  return REX_KERNEL_STATE()->user_profile()->xuid() + user_index;
}

std::string ExtraName(uint32_t user_index) {
  return "Player " + std::to_string(user_index + 1);
}

u32 PfXamUserGetSigninState(u32 user_index) {
  if (IsExtraLocalProfile(user_index)) {
    return kSignedInLocally;
  }
  return xam::XamUserGetSigninState_entry(user_index);
}

i32 PfXamUserGetSigninInfo(u32 user_index, u32 flags, ppc_ptr_t<xam::X_USER_SIGNIN_INFO> info) {
  if (!IsExtraLocalProfile(user_index) || !info) {
    return xam::XamUserGetSigninInfo_entry(user_index, flags, info);
  }
  std::memset(info.host_address(), 0, sizeof(xam::X_USER_SIGNIN_INFO));
  info->xuid = ExtraXuid(user_index);
  info->signin_state = kSignedInLocally;
  std::strncpy(info->name, ExtraName(user_index).c_str(), sizeof(info->name) - 1);
  return kSuccess;
}

i32 PfXamUserGetXUID(u32 user_index, u32 type_mask, mapped_u64 xuid_ptr) {
  if (!IsExtraLocalProfile(user_index)) {
    return xam::XamUserGetXUID_entry(user_index, type_mask, xuid_ptr);
  }
  if (!xuid_ptr) {
    return static_cast<i32>(kInvalidArg);
  }
  // Same profile type as player 1, so the same type masks succeed.
  if (REX_KERNEL_STATE()->user_profile()->type() & type_mask) {
    *xuid_ptr = ExtraXuid(user_index);
    return kSuccess;
  }
  *xuid_ptr = 0;
  return xam::XamUserGetXUID_entry(user_index, type_mask, xuid_ptr);
}

u32 PfXamUserGetName(u32 user_index, mapped_string buffer, u32 buffer_len) {
  if (!IsExtraLocalProfile(user_index) || !buffer || buffer_len == 0) {
    return xam::XamUserGetName_entry(user_index, buffer, buffer_len);
  }
  const std::string name = ExtraName(user_index);
  const uint32_t len = std::min<uint32_t>(buffer_len, 16);
  std::memset(buffer.host_address(), 0, len);
  std::memcpy(buffer.host_address(), name.c_str(), std::min<size_t>(name.size(), len - 1));
  return kSuccess;
}

u32 PfXamUserCheckPrivilege(u32 user_index, u32 mask, mapped_u32 out_value) {
  // Players 2 to 4 get whatever player 1 gets.
  return xam::XamUserCheckPrivilege_entry(IsExtraLocalProfile(user_index) ? 0 : user_index, mask,
                                          out_value);
}

u32 PfXamUserAreUsersFriends(u32 user_index, u32 unk1, u32 unk2, mapped_u32 out_value,
                             u32 overlapped_ptr) {
  return xam::XamUserAreUsersFriends_entry(IsExtraLocalProfile(user_index) ? 0 : user_index, unk1,
                                           unk2, out_value, overlapped_ptr);
}

u32 PfXamUserReadProfileSettings(u32 title_id, u32 user_index, u32 xuid_count, mapped_u64 xuids,
                                 u32 setting_count, mapped_u32 setting_ids,
                                 mapped_u32 buffer_size_ptr, mapped_void buffer_ptr,
                                 ppc_ptr_t<rex::system::XAM_OVERLAPPED> overlapped) {
  if (!IsExtraLocalProfile(user_index) || xuid_count != 0) {
    return xam::XamUserReadProfileSettings_entry(title_id, user_index, xuid_count, xuids,
                                                 setting_count, setting_ids, buffer_size_ptr,
                                                 buffer_ptr, overlapped);
  }
  // Players 2 to 4 read player 1's settings (the SDK keeps one profile).
  const u32 result = xam::XamUserReadProfileSettings_entry(
      title_id, 0, xuid_count, xuids, setting_count, setting_ids, buffer_size_ptr, buffer_ptr,
      overlapped);

  // Each returned setting names the player it belongs to. Relabel them, but
  // only if the buffer really holds a result: the SDK writes a header of
  // {count, guest pointer to the settings right after it}.
  auto* header = static_cast<rex::be<uint32_t>*>(buffer_ptr.host_address());
  if (header && buffer_size_ptr &&
      static_cast<uint32_t>(*buffer_size_ptr) >=
          8 + setting_count * sizeof(rex::system::xam::X_USER_PROFILE_SETTING) &&
      static_cast<uint32_t>(header[0]) == setting_count &&
      static_cast<uint32_t>(header[1]) == buffer_ptr.guest_address() + 8) {
    auto* settings =
        reinterpret_cast<rex::system::xam::X_USER_PROFILE_SETTING*>(&header[2]);
    for (uint32_t i = 0; i < setting_count; ++i) {
      settings[i].user_index = static_cast<uint32_t>(user_index);
    }
  }
  return result;
}

}  // namespace

REX_HOOK(__imp__XamUserGetSigninState, PfXamUserGetSigninState)
REX_HOOK(__imp__XamUserGetSigninInfo, PfXamUserGetSigninInfo)
REX_HOOK(__imp__XamUserGetXUID, PfXamUserGetXUID)
REX_HOOK(__imp__XamUserGetName, PfXamUserGetName)
REX_HOOK(__imp__XamUserCheckPrivilege, PfXamUserCheckPrivilege)
REX_HOOK(__imp__XamUserAreUsersFriends, PfXamUserAreUsersFriends)
REX_HOOK(__imp__XamUserReadProfileSettings, PfXamUserReadProfileSettings)
