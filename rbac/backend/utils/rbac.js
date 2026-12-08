const Role = require("../models/Role");
const User = require("../models/User");

// Nhung quyen trong danh sach ma nguoi goi KHONG co (dung chong leo thang dac quyen)
const missingPermissions = (codes, myPermissions) =>
  [...new Set(codes)].filter((c) => !myPermissions.has(c));

// user co phai super-admin active cuoi cung khong
async function isLastSuperAdmin(user) {
  const sa = await Role.findOne({ code: "super-admin" });
  if (
    !sa ||
    !user.roles.some((r) => String(r._id || r) === String(sa._id))
  )
    return false;
  const others = await User.countDocuments({
    _id: { $ne: user._id },
    status: "active",
    roles: sa._id,
  });
  return others === 0;
}

module.exports = { missingPermissions, isLastSuperAdmin };
