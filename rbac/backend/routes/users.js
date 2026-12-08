const express = require("express");
const bcrypt = require("bcryptjs");
const User = require("../models/User");
const Role = require("../models/Role");
const { authenticate, requirePermission } = require("../middleware/auth");
const { missingPermissions, isLastSuperAdmin } = require("../utils/rbac");
const {
  fail,
  detail,
  notAllowedFields,
  isObjectId,
  parsePaging,
  parseSort,
  escapeRegex,
  pageMeta,
  userView,
  roleSummary,
} = require("../utils/http");

const router = express.Router();
router.use(authenticate); // moi endpoint duoi day deu can dang nhap

// Middleware nap user theo :userId (bo qua user da xoa mem)
async function loadUser(req, res, next) {
  const { userId } = req.params;
  const user = isObjectId(userId)
    ? await User.findOne({ _id: userId, status: { $ne: "deleted" } }).populate(
        "roles"
      )
    : null;
  if (!user)
    return fail(res, 404, "USER_NOT_FOUND", "Không tìm thấy người dùng.");
  req.target = user;
  next();
}

// Middleware nap role theo :roleId
async function loadRole(req, res, next) {
  // TODO: tu viet tuong tu loadUser, neu khong tim thay tra 404 ROLE_NOT_FOUND va gan req.role = role
  return fail(res, 501, "NOT_IMPLEMENTED", "TODO: implement loadRole.");
}

// GET /users - Danh sach (tim kiem, loc, phan trang)
router.get("/", requirePermission("users:read"), async (req, res) => {
  const q = req.query;
  const details = [];
  const { page, limit } = parsePaging(q, details);
  const sort = parseSort(
    q.sort || "-createdAt",
    ["fullName", "email", "createdAt", "lastLoginAt"],
    details
  );
  if (q.status && !["active", "locked"].includes(q.status))
    details.push(
      detail("status", "INVALID_VALUE", "status phải là active hoặc locked.")
    );
  // TODO: kiem tra q.roleId (phai la ObjectId hop le) va q.q (toi thieu 2 ky tu)

  if (details.length)
    return fail(
      res,
      400,
      "INVALID_QUERY_PARAMETER",
      "Tham số truy vấn không hợp lệ.",
      details
    );

  const filter = { status: q.status || { $ne: "deleted" } };
  if (q.roleId) filter.roles = q.roleId; // mang chua phan tu roleId
  if (q.q) {
    const re = { $regex: escapeRegex(String(q.q).trim()), $options: "i" };
    filter.$or = [{ fullName: re }, { email: re }];
  }

  const [items, totalItems] = await Promise.all([
    User.find(filter)
      .sort({ ...sort, _id: 1 })
      .skip((page - 1) * limit)
      .limit(limit)
      .populate("roles"),
    User.countDocuments(filter),
  ]);
  res.json({
    data: items.map(userView),
    meta: pageMeta(page, limit, totalItems),
  });
});

const PASSWORD_RE = /^(?=.*[A-Z])(?=.*\d)(?=.*[^A-Za-z0-9]).{8,}$/;

// POST /users - Tao nguoi dung
router.post("/", requirePermission("users:create"), async (req, res) => {
  const body = req.body || {};
  // 1. Allow-list: chi nhan cac truong nay
  const details = notAllowedFields(body, [
    "email",
    "fullName",
    "phone",
    "password",
    "roleIds",
  ]);
  if (!body.password)
    details.push(detail("password", "REQUIRED", "Mật khẩu không được để trống."));
  else if (!PASSWORD_RE.test(body.password))
    details.push(
      detail(
        "password",
        "WEAK_PASSWORD",
        "Mật khẩu tối thiểu 8 ký tự, có chữ hoa, chữ số và ký tự đặc biệt."
      )
    );
  // TODO: kiem tra body.roleIds (neu co) phai la mang ObjectId hop le
  if (details.length)
    return fail(
      res,
      400,
      "VALIDATION_ERROR",
      "Dữ liệu đầu vào không hợp lệ.",
      details
    );

  // 2. Vai tro: co roleIds -> can roles:assign, moi role phai ton tai, khong vuot quyen nguoi goi
  let roles = [];
  const roleIds = [...new Set(body.roleIds || [])];
  if (roleIds.length) {
    if (!req.permissions.has("roles:assign"))
      return fail(
        res,
        403,
        "FORBIDDEN",
        "Gán role khi tạo người dùng cần quyền roles:assign."
      );
    roles = await Role.find({ _id: { $in: roleIds } });
    if (roles.length !== roleIds.length)
      return fail(
        res,
        400,
        "ROLE_NOT_FOUND",
        "Có role không tồn tại trong roleIds."
      );
    // TODO: dung missingPermissions(...) de chan leo thang dac quyen -> 403 PRIVILEGE_ESCALATION
  } else {
    roles = await Role.find({ code: "member" }); // mac dinh
  }

  // 3. Email trung -> 409 (kiem tra truoc de tra loi ro rang; unique index la luoi an toan)
  if (
    body.email &&
    (await User.exists({ email: String(body.email).trim().toLowerCase() }))
  )
    return fail(res, 409, "EMAIL_ALREADY_EXISTS", "Email đã được sử dụng.");

  // 4. Tao - loi validation cua schema duoc error handler chuyen thanh 400
  const user = await User.create({
    email: body.email,
    fullName: body.fullName,
    phone: body.phone ?? null,
    passwordHash: await bcrypt.hash(body.password, 10),
    roles: roles.map((r) => r._id),
  });
  await user.populate("roles");
  res.status(201).location(`${req.baseUrl}/${user._id}`).json(userView(user));
});

// GET /users/:userId - Chi tiet
router.get("/:userId", requirePermission("users:read"), loadUser, (req, res) =>
  res.json(userView(req.target))
);

// PATCH /users/:userId - Cap nhat mot phan
router.patch(
  "/:userId",
  requirePermission("users:update"),
  loadUser,
  async (req, res) => {
    // TODO (muc III.2.5):
    // 1. Allow-list fullName, phone, email, status; truong khac -> 400 VALIDATION_ERROR (FIELD_NOT_ALLOWED)
    // 2. status chi nhan "active" | "locked"
    // 3. Khi chuyen sang locked: chinh minh -> 403 SELF_ACTION_FORBIDDEN; super-admin cuoi cung -> 409 LAST_SUPER_ADMIN
    // 4. Doi email sang email da co -> 409 EMAIL_ALREADY_EXISTS
    // 5. Chi gan nhung truong co trong body, goi await req.target.save(), tra res.json(userView(req.target))
    return fail(res, 501, "NOT_IMPLEMENTED", "TODO: implement PATCH /users/:userId.");
  }
);

// DELETE /users/:userId - Xoa mem
router.delete(
  "/:userId",
  requirePermission("users:delete"),
  loadUser,
  async (req, res) => {
    // TODO (muc III.2.6):
    // 1. Chan tu xoa -> 403 SELF_ACTION_FORBIDDEN
    // 2. Chan xoa super-admin active cuoi cung -> 409 LAST_SUPER_ADMIN
    // 3. Dat req.target.status = "deleted", await req.target.save(), tra res.status(204).end()
    return fail(res, 501, "NOT_IMPLEMENTED", "TODO: implement DELETE /users/:userId.");
  }
);

// GET /users/:userId/roles - Vai tro cua nguoi dung
router.get(
  "/:userId/roles",
  requirePermission("users:read"),
  loadUser,
  (req, res) => {
    // TODO (muc II.3.8): tra { data: req.target.roles.map(roleSummary), meta: { totalItems: req.target.roles.length } }
    return fail(res, 501, "NOT_IMPLEMENTED", "TODO: implement GET /users/:userId/roles.");
  }
);

// PUT /users/:userId/roles/:roleId - Gan vai tro (idempotent)
router.put(
  "/:userId/roles/:roleId",
  requirePermission("roles:assign"),
  loadUser,
  loadRole,
  async (req, res) => {
    const missing = missingPermissions(req.role.permissions, req.permissions);
    if (missing.length)
      return fail(
        res,
        403,
        "PRIVILEGE_ESCALATION",
        `Không thể gán role '${req.role.code}' vì bạn không có quyền: ${missing.join(", ")}.`
      );
    await User.updateOne(
      { _id: req.target._id },
      { $addToSet: { roles: req.role._id } }
    ); // khong tao ban trung
    res.status(204).end();
  }
);

// DELETE /users/:userId/roles/:roleId - Go vai tro (idempotent)
router.delete(
  "/:userId/roles/:roleId",
  requirePermission("roles:assign"),
  loadUser,
  loadRole,
  async (req, res) => {
    // TODO (muc III.2.7):
    // 1. Chan tu go vai tro cua chinh minh -> 403 SELF_ACTION_FORBIDDEN
    // 2. Chong leo thang (missingPermissions) -> 403 PRIVILEGE_ESCALATION
    // 3. Neu go super-admin khoi super-admin active cuoi cung -> 409 LAST_SUPER_ADMIN
    // 4. Dung User.updateOne({ _id: req.target._id }, { $pull: { roles: req.role._id } }), tra 204
    return fail(res, 501, "NOT_IMPLEMENTED", "TODO: implement DELETE /users/:userId/roles/:roleId.");
  }
);

module.exports = router;
