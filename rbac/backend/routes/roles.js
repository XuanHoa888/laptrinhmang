const express = require("express");
const Role = require("../models/Role");
const User = require("../models/User");
const Permission = require("../models/Permission");
const { authenticate, requirePermission } = require("../middleware/auth");
const { missingPermissions } = require("../utils/rbac");
const {
  fail,
  detail,
  notAllowedFields,
  isObjectId,
  parsePaging,
  parseSort,
  escapeRegex,
  pageMeta,
  roleView,
} = require("../utils/http");

const router = express.Router();
router.use(authenticate);

// So nguoi dung (chua bi xoa) dang mang role
const countUsers = (roleId) =>
  User.countDocuments({ roles: roleId, status: { $ne: "deleted" } });

// Kiem tra mang ma quyen: dung kieu va ton tai trong danh muc
async function checkPermissionList(perms) {
  if (!Array.isArray(perms) || !perms.every((p) => typeof p === "string"))
    return {
      status: 400,
      code: "VALIDATION_ERROR",
      details: [
        detail("permissions", "INVALID_TYPE", "permissions phải là mảng mã quyền."),
      ],
    };
  const known = new Set(
    (await Permission.find({ code: { $in: perms } })).map((p) => p.code)
  );
  const unknown = perms.filter((p) => !known.has(p));
  if (unknown.length)
    return {
      status: 400,
      code: "PERMISSION_NOT_FOUND",
      details: unknown.map((p) =>
        detail("permissions", "NOT_FOUND", `Quyền '${p}' không tồn tại.`)
      ),
    };
  return null;
}

// Middleware nap role theo :roleId
async function loadRole(req, res, next) {
  // TODO: kiem tra isObjectId(req.params.roleId), tim Role.findById, khong co -> 404 ROLE_NOT_FOUND
  return fail(res, 501, "NOT_IMPLEMENTED", "TODO: implement loadRole.");
}

// GET /roles - Danh sach vai tro
router.get("/", requirePermission("roles:read"), async (req, res) => {
  // TODO (muc II.3.9 & III.2.8):
  // - parsePaging, parseSort (mac dinh "name", cho phep ["name", "code", "createdAt"])
  // - q (neu co) tim trong name / code (kiem tra >= 2 ky tu neu can)
  // - Tinh userCount cho tung role bang Promise.all(roles.map((r) => countUsers(r._id)))
  // - Tra { data: ..., meta: ... }
  return fail(res, 501, "NOT_IMPLEMENTED", "TODO: implement GET /roles.");
});

// POST /roles - Tao vai tro
router.post("/", requirePermission("roles:create"), async (req, res) => {
  // TODO (muc II.3.9 & III.2.8):
  // - Allow-list: ["code", "name", "description", "permissions"]
  // - Goi checkPermissionList neu co permissions
  // - Chong leo thang: moi quyen cap phai nam trong req.permissions -> 403 PRIVILEGE_ESCALATION
  // - Trung code -> 409 ROLE_CODE_EXISTS
  // - Tao role, tra 201 + header Location + roleView(role, 0)
  return fail(res, 501, "NOT_IMPLEMENTED", "TODO: implement POST /roles.");
});

// GET /roles/:roleId - Chi tiet vai tro
router.get(
  "/:roleId",
  requirePermission("roles:read"),
  loadRole,
  async (req, res) => {
    // TODO: tinh userCount va tra roleView(req.role, userCount)
    return fail(res, 501, "NOT_IMPLEMENTED", "TODO: implement GET /roles/:roleId.");
  }
);

// PATCH /roles/:roleId - Sua ten, mo ta
router.patch(
  "/:roleId",
  requirePermission("roles:update"),
  loadRole,
  async (req, res) => {
    // TODO (muc II.3.9): chi nhan ["name", "description"] (gui code, isSystem, permissions -> 400 FIELD_NOT_ALLOWED)
    return fail(res, 501, "NOT_IMPLEMENTED", "TODO: implement PATCH /roles/:roleId.");
  }
);

// DELETE /roles/:roleId - Xoa vai tro
router.delete(
  "/:roleId",
  requirePermission("roles:delete"),
  loadRole,
  async (req, res) => {
    // TODO (muc II.3.9 & III.2.8):
    // - isSystem -> 409 SYSTEM_ROLE_PROTECTED
    // - countUsers > 0 -> 409 ROLE_IN_USE
    // - deleteOne() va tra 204
    return fail(res, 501, "NOT_IMPLEMENTED", "TODO: implement DELETE /roles/:roleId.");
  }
);

// GET /roles/:roleId/permissions - Quyen cua vai tro
router.get(
  "/:roleId/permissions",
  requirePermission("roles:read"),
  loadRole,
  async (req, res) => {
    // TODO (muc II.3.10): truy van Permission theo req.role.permissions, tra { data, meta: { totalItems } }
    return fail(res, 501, "NOT_IMPLEMENTED", "TODO: implement GET /roles/:roleId/permissions.");
  }
);

// PUT /roles/:roleId/permissions - Thay toan bo bo quyen
router.put(
  "/:roleId/permissions",
  requirePermission("roles:update"),
  loadRole,
  async (req, res) => {
    // TODO (muc II.3.10 & III.2.8):
    // - Allow-list: ["permissions"], kiem tra checkPermissionList
    // - isSystem -> 409 SYSTEM_ROLE_PROTECTED
    // - Chong leo thang tren PHAN THAY DOI (quyen them vao va quyen bi bot di) -> 403 PRIVILEGE_ESCALATION
    // - Luu va tra 200 roleView
    return fail(res, 501, "NOT_IMPLEMENTED", "TODO: implement PUT /roles/:roleId/permissions.");
  }
);

module.exports = router;
