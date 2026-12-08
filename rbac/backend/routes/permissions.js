const express = require("express");
const Permission = require("../models/Permission");
const { authenticate, requirePermission } = require("../middleware/auth");
const { fail } = require("../utils/http");

const router = express.Router();
router.use(authenticate);

// GET /permissions - Danh muc quyen
router.get("/", requirePermission("permissions:read"), async (req, res) => {
  // TODO (muc II.3.11 & III.2.8):
  // - Loc theo req.query.resource neu co (vi du ?resource=users)
  // - Sap xep theo { resource: 1, code: 1 }
  // - Tra { data: items.map(...), meta: { totalItems: items.length } }
  return fail(res, 501, "NOT_IMPLEMENTED", "TODO: implement GET /permissions.");
});

module.exports = router;
