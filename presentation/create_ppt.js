const pptxgen = require("pptxgenjs");
const React = require("react");
const ReactDOMServer = require("react-dom/server");
const sharp = require("sharp");

const {
  FaExclamationTriangle,
  FaCodeBranch,
  FaRandom,
  FaCrosshairs,
  FaProjectDiagram,
  FaSearchPlus,
  FaBalanceScale,
  FaServer,
} = require("react-icons/fa");

const C = {
  darkBlue: "065A82",
  midBlue: "1C7293",
  teal: "028090",
  mint: "02C39A",
  lightMint: "5EEAD4",
  cream: "F0F7FA",
  white: "FFFFFF",
  darkText: "1E293B",
  midText: "475569",
  lightText: "94A3B8",
  accent: "02C39A",
  accentDark: "028090",
  darkPanel: "0B3D5C",
  red: "C0392B",
};

const makeShadow = () => ({
  type: "outer", color: "000000", blur: 6, offset: 2, angle: 135, opacity: 0.12,
});

function renderIconSvg(IconComponent, color, size) {
  return ReactDOMServer.renderToStaticMarkup(
    React.createElement(IconComponent, { color, size: String(size) })
  );
}

async function iconToBase64Png(IconComponent, color, size = 256) {
  const svg = renderIconSvg(IconComponent, color, size);
  const pngBuffer = await sharp(Buffer.from(svg)).png().toBuffer();
  return "image/png;base64," + pngBuffer.toString("base64");
}

async function main() {
  const icons = {
    warning: await iconToBase64Png(FaExclamationTriangle, "#02C39A", 256),
    branchMint: await iconToBase64Png(FaCodeBranch, "#02C39A", 256),
    random: await iconToBase64Png(FaRandom, "#02C39A", 256),
    crosshair: await iconToBase64Png(FaCrosshairs, "#02C39A", 256),
    tree: await iconToBase64Png(FaProjectDiagram, "#FFFFFF", 256),
    microscope: await iconToBase64Png(FaSearchPlus, "#02C39A", 256),
    balance: await iconToBase64Png(FaBalanceScale, "#02C39A", 256),
    server: await iconToBase64Png(FaServer, "#02C39A", 256),
  };

  let pres = new pptxgen();
  pres.layout = "LAYOUT_16x9";
  pres.author = "Yunxiang Wu";
  pres.title = "CAS: 覆盖率导向的浮点输入选择";

  // ================================================================
  // P1 — 问题定义 (dark) — 嵌套分支代码示例 + 说明
  // ================================================================
  let s1 = pres.addSlide();
  s1.background = { color: C.darkBlue };

  s1.addText("浮点函数的分支覆盖问题", {
    x: 0.5, y: 0.3, w: 9.0, h: 0.6,
    fontSize: 32, fontFace: "Calibri", color: C.white, bold: true,
  });

  // Left: code example in dark panel
  s1.addShape(pres.shapes.RECTANGLE, {
    x: 0.5, y: 1.1, w: 4.5, h: 3.4,
    fill: { color: C.darkPanel }, rectRadius: 0.1, shadow: makeShadow(),
  });
  s1.addText("代码示例", {
    x: 0.7, y: 1.2, w: 4.1, h: 0.4,
    fontSize: 14, fontFace: "Calibri", color: C.mint, bold: true,
  });
  s1.addText(
    "double f(double x, double y) {\n  if (x > 0.5) {\n    if (y < 1e-3)\n      return 1.0;\n    else\n      return 2.0;\n  } else\n    return 0.0;\n}",
    {
      x: 0.7, y: 1.65, w: 4.1, h: 2.6,
      fontSize: 12, fontFace: "Consolas", color: C.lightMint, lineSpacingMultiple: 1.25,
    }
  );

  // Right: explanation
  s1.addShape(pres.shapes.RECTANGLE, {
    x: 5.2, y: 1.1, w: 4.3, h: 3.4,
    fill: { color: C.darkPanel }, rectRadius: 0.1, shadow: makeShadow(),
  });
  s1.addText("分支条件嵌套 → 路径依赖", {
    x: 5.4, y: 1.2, w: 3.9, h: 0.6,
    fontSize: 18, fontFace: "Calibri", color: C.mint, bold: true,
  });
  s1.addText(
    "内层分支的可达性取决于外层条件\n\n例如：达到“y < 1e-3”需要先满足“x > 0.5”\n\n要同时满足多个条件\n→ 随机采样难以命中",
    {
      x: 5.4, y: 1.9, w: 3.9, h: 2.2,
      fontSize: 14, fontFace: "Calibri", color: C.lightMint, lineSpacingMultiple: 1.35,
    }
  );

  // ================================================================
  // P2 — CAS 系统架构 (dark)
  // ================================================================
  let s2 = pres.addSlide();
  s2.background = { color: C.darkBlue };

  s2.addText("CAS 系统架构", {
    x: 0.5, y: 0.15, w: 9.0, h: 0.5,
    fontSize: 28, fontFace: "Calibri", color: C.white, bold: true,
  });

  // === Main data-flow pipeline ===
  const genBox = { x: 0.3, y: 0.85, w: 2.1, h: 0.6 };
  const evalBox = { x: 2.7, y: 0.85, w: 1.7, h: 0.6 };
  const selBox = { x: 4.7, y: 0.85, w: 1.5, h: 0.6 };
  const solveBox = { x: 6.5, y: 0.85, w: 3.2, h: 0.6 };

  s2.addShape(pres.shapes.RECTANGLE, { x: genBox.x, y: genBox.y, w: genBox.w, h: genBox.h, fill: { color: C.midBlue }, rectRadius: 0.08, shadow: makeShadow() });
  s2.addText("输入生成器", { x: genBox.x, y: genBox.y, w: genBox.w, h: genBox.h, fontSize: 14, fontFace: "Calibri", color: C.white, bold: true, align: "center", valign: "middle" });

  s2.addText("→", { x: 2.45, y: 0.85, w: 0.25, h: 0.6, fontSize: 22, fontFace: "Calibri", color: C.mint, align: "center", valign: "middle" });

  s2.addShape(pres.shapes.RECTANGLE, { x: evalBox.x, y: evalBox.y, w: evalBox.w, h: evalBox.h, fill: { color: C.midBlue }, rectRadius: 0.08, shadow: makeShadow() });
  s2.addText("质量评估", { x: evalBox.x, y: evalBox.y, w: evalBox.w, h: evalBox.h, fontSize: 14, fontFace: "Calibri", color: C.white, bold: true, align: "center", valign: "middle" });

  s2.addText("→", { x: 4.45, y: 0.85, w: 0.25, h: 0.6, fontSize: 22, fontFace: "Calibri", color: C.mint, align: "center", valign: "middle" });

  s2.addShape(pres.shapes.RECTANGLE, { x: selBox.x, y: selBox.y, w: selBox.w, h: selBox.h, fill: { color: C.midBlue }, rectRadius: 0.08, shadow: makeShadow() });
  s2.addText("种子选择", { x: selBox.x, y: selBox.y, w: selBox.w, h: selBox.h, fontSize: 14, fontFace: "Calibri", color: C.white, bold: true, align: "center", valign: "middle" });

  s2.addText("→", { x: 6.25, y: 0.85, w: 0.25, h: 0.6, fontSize: 22, fontFace: "Calibri", color: C.mint, align: "center", valign: "middle" });

  s2.addShape(pres.shapes.RECTANGLE, { x: solveBox.x, y: solveBox.y, w: solveBox.w, h: solveBox.h, fill: { color: C.teal }, rectRadius: 0.08, shadow: makeShadow() });
  s2.addText("求解器", { x: solveBox.x, y: solveBox.y, w: solveBox.w, h: solveBox.h, fontSize: 14, fontFace: "Calibri", color: C.white, bold: true, align: "center", valign: "middle" });

  // === Solver sub-aspects ===
  s2.addShape(pres.shapes.RECTANGLE, {
    x: 6.5, y: 1.6, w: 3.2, h: 1.3,
    fill: { color: C.darkPanel }, rectRadius: 0.1, shadow: makeShadow(),
  });
  const solveItems = [
    "固定覆盖目标",
    "分支森林 + 目标覆盖差距",
    "ULP 级精修",
  ];
  solveItems.forEach((txt, i) => {
    s2.addShape(pres.shapes.RECTANGLE, {
      x: 6.7, y: 1.72 + i * 0.38, w: 2.8, h: 0.3,
      fill: { color: C.teal }, rectRadius: 0.04,
    });
    s2.addText(txt, {
      x: 6.7, y: 1.72 + i * 0.38, w: 2.8, h: 0.3,
      fontSize: 11, fontFace: "Calibri", color: C.white, bold: true, align: "center", valign: "middle",
    });
  });

  // Arrow from 求解器 down to sub-aspects
  s2.addShape(pres.shapes.LINE, { x: 8.1, y: 1.45, w: 0, h: 0.15, line: { color: C.mint, width: 1.5 } });

  // === Feedback loop ===
  // Line from solver sub-aspects bottom → down → left → up to 输入生成器
  s2.addShape(pres.shapes.LINE, { x: 8.1, y: 2.9, w: 0, h: 0.35, line: { color: C.lightMint, width: 1.5 } });
  s2.addShape(pres.shapes.LINE, { x: 1.35, y: 3.25, w: 6.75, h: 0, line: { color: C.lightMint, width: 1.5 } });
  s2.addShape(pres.shapes.LINE, { x: 1.35, y: 1.45, w: 0, h: 1.8, line: { color: C.lightMint, width: 1.5 } });
  s2.addText("← 新覆盖反馈", {
    x: 3.5, y: 3.05, w: 2.5, h: 0.35,
    fontSize: 12, fontFace: "Calibri", color: C.lightMint, align: "center", valign: "middle",
  });

  // === System layer ===
  // 自适应时间分配
  s2.addShape(pres.shapes.RECTANGLE, {
    x: 0.3, y: 3.7, w: 2.85, h: 0.65,
    fill: { color: C.accent }, rectRadius: 0.08, shadow: makeShadow(),
  });
  s2.addText("自适应时间分配", {
    x: 0.3, y: 3.7, w: 2.85, h: 0.65,
    fontSize: 13, fontFace: "Calibri", color: C.darkPanel, bold: true, align: "center", valign: "middle",
  });

  // 轮次并发架构 container
  s2.addShape(pres.shapes.RECTANGLE, {
    x: 3.4, y: 3.7, w: 6.3, h: 1.75,
    fill: { color: C.darkPanel }, rectRadius: 0.1, shadow: makeShadow(),
  });
  s2.addText("轮次并发架构", {
    x: 3.6, y: 3.75, w: 2.5, h: 0.35,
    fontSize: 13, fontFace: "Calibri", color: C.lightMint, bold: true,
  });

  // P0 box
  s2.addShape(pres.shapes.RECTANGLE, {
    x: 3.8, y: 4.15, w: 5.5, h: 0.4,
    fill: { color: C.mint }, rectRadius: 0.05,
  });
  s2.addText("P0: 分配实验管理", {
    x: 3.8, y: 4.15, w: 5.5, h: 0.4,
    fontSize: 11, fontFace: "Calibri", color: C.darkPanel, bold: true, align: "center", valign: "middle",
  });

  // Shared state
  s2.addShape(pres.shapes.RECTANGLE, {
    x: 4.2, y: 4.65, w: 4.7, h: 0.3,
    fill: { color: C.midBlue }, rectRadius: 0.03,
  });
  s2.addText("共享状态 (rw-lock): 全局覆盖情况、分配方案等", {
    x: 4.2, y: 4.65, w: 4.7, h: 0.3,
    fontSize: 9, fontFace: "Calibri", color: C.white, align: "center", valign: "middle",
  });

  // Workers
  s2.addShape(pres.shapes.RECTANGLE, { x: 3.8, y: 5.05, w: 2.5, h: 0.3, fill: { color: C.accent }, rectRadius: 0.03 });
  s2.addText("Worker 1: 完整轮次", { x: 3.8, y: 5.05, w: 2.5, h: 0.3, fontSize: 9.5, fontFace: "Calibri", color: C.white, align: "center", valign: "middle" });
  s2.addShape(pres.shapes.RECTANGLE, { x: 6.6, y: 5.05, w: 2.5, h: 0.3, fill: { color: C.accent }, rectRadius: 0.03 });
  s2.addText("Worker N: 完整轮次", { x: 6.6, y: 5.05, w: 2.5, h: 0.3, fontSize: 9.5, fontFace: "Calibri", color: C.white, align: "center", valign: "middle" });

  // Connecting line from 自适应时间分配 up to pipeline
  s2.addShape(pres.shapes.LINE, { x: 1.72, y: 3.7, w: 0, h: 0.15, line: { color: C.accent, width: 1, dashType: "dash" } });

  // ================================================================
  // P3 — 贡献点总览 (light)
  // ================================================================
  let s3 = pres.addSlide();
  s3.background = { color: C.cream };

  s3.addText("贡献点总览", {
    x: 0.5, y: 0.3, w: 9.0, h: 0.6,
    fontSize: 32, fontFace: "Calibri", color: C.darkText, bold: true,
  });

  // Top-level: C1
  s3.addShape(pres.shapes.RECTANGLE, {
    x: 2.5, y: 1.15, w: 5.0, h: 0.7,
    fill: { color: C.darkBlue }, rectRadius: 0.08, shadow: makeShadow(),
  });
  s3.addText("C1: 生成与求解分离 — 基于质量评估的种子选择", {
    x: 2.5, y: 1.15, w: 5.0, h: 0.7,
    fontSize: 15, fontFace: "Calibri", color: C.white, bold: true, align: "center", valign: "middle",
  });

  // Three branches
  const branches = [
    { label: "生成端", color: C.midBlue, x: 0.5, y: 2.3, items: ["C2: 优化输入生成器（数值分类 + 维度间关联）"] },
    { label: "求解端", color: C.teal, x: 3.6, y: 2.3, items: [
      "C3: 目标驱动求解",
      "C4: 建立分支森林模型与定义目标覆盖差距",
      "C5: 突破求解器精度局限的 ULP 级精修策略"
    ]},
    { label: "系统层", color: C.accent, x: 6.7, y: 2.3, items: [
      "C6: 自适应时间分配",
      "C7: 轮次(生成+求解)并发架构"
    ]},
  ];

  s3.addShape(pres.shapes.LINE, { x: 5.0, y: 1.85, w: 0, h: 0.45, line: { color: C.midText, width: 1.5 } });
  s3.addShape(pres.shapes.LINE, { x: 2.0, y: 2.3, w: 3.0, h: 0, line: { color: C.midText, width: 1.5 } });
  s3.addShape(pres.shapes.LINE, { x: 5.0, y: 2.3, w: 3.2, h: 0, line: { color: C.midText, width: 1.5 } });

  branches.forEach((br) => {
    s3.addShape(pres.shapes.RECTANGLE, {
      x: br.x, y: br.y, w: 2.8, h: 0.45,
      fill: { color: br.color }, rectRadius: 0.06,
    });
    s3.addText(br.label, {
      x: br.x, y: br.y, w: 2.8, h: 0.45,
      fontSize: 14, fontFace: "Calibri", color: C.white, bold: true, align: "center", valign: "middle",
    });
    br.items.forEach((item, j) => {
      const iy = br.y + 0.6 + j * 0.65;
      s3.addShape(pres.shapes.RECTANGLE, {
        x: br.x + 0.1, y: iy, w: 2.6, h: 0.55,
        fill: { color: C.white }, rectRadius: 0.06, shadow: makeShadow(),
      });
      s3.addText(item, {
        x: br.x + 0.2, y: iy, w: 2.4, h: 0.55,
        fontSize: 12, fontFace: "Calibri", color: C.darkText, valign: "middle",
      });
    });
  });

  // ================================================================
  // P4 — C1: 生成与求解分离
  // ================================================================
  let s4 = pres.addSlide();
  s4.background = { color: C.cream };

  s4.addImage({ data: icons.branchMint, x: 0.5, y: 0.25, w: 0.5, h: 0.5 });
  s4.addText("C1: 生成与求解分离", {
    x: 1.1, y: 0.25, w: 8.4, h: 0.55,
    fontSize: 28, fontFace: "Calibri", color: C.darkText, bold: true, valign: "middle",
  });

  // Problem card
  s4.addShape(pres.shapes.RECTANGLE, {
    x: 0.5, y: 1.1, w: 9.0, h: 1.8,
    fill: { color: C.white }, shadow: makeShadow(),
  });
  s4.addText("CoverMe 的问题", {
    x: 0.7, y: 1.2, w: 8.6, h: 0.4,
    fontSize: 17, fontFace: "Calibri", color: C.red, bold: true,
  });
  const c1p = [
    "求解包含数百次评估 → 起点差则浪费严重",
    "生成 (get_float) 直接送入求解 → 无质量门控",
  ];
  c1p.forEach((txt, i) => {
    s4.addText([
      { text: "• ", options: { color: C.red, bold: true, fontSize: 14 } },
      { text: txt, options: { color: C.darkText, fontSize: 14 } },
    ], {
      x: 0.8, y: 1.75 + i * 0.5, w: 8.4, h: 0.4,
      fontFace: "Calibri", valign: "top",
    });
  });

  // Approach card
  s4.addShape(pres.shapes.RECTANGLE, {
    x: 0.5, y: 3.1, w: 9.0, h: 2.2,
    fill: { color: C.white }, shadow: makeShadow(),
  });
  s4.addText("我们的思路", {
    x: 0.7, y: 3.2, w: 8.6, h: 0.4,
    fontSize: 17, fontFace: "Calibri", color: C.accentDark, bold: true,
  });
  const c1a = [
    "生成种子 → 评估对未覆盖分支的质量 → 评分",
    "选择最高评分种子作为求解起点",
    "生成阶段：能快速覆盖简单分支",
    "精选种子进入求解：更接近边界 → 成功率更高",
  ];
  c1a.forEach((txt, i) => {
    s4.addText([
      { text: "• ", options: { color: C.mint, bold: true, fontSize: 14 } },
      { text: txt, options: { color: C.darkText, fontSize: 14 } },
    ], {
      x: 0.8, y: 3.75 + i * 0.4, w: 8.4, h: 0.35,
      fontFace: "Calibri", valign: "top",
    });
  });

  // ================================================================
  // P4 — C2: 占位页
  // ================================================================
  let s5 = pres.addSlide();
  s5.background = { color: C.cream };

  s5.addImage({ data: icons.random, x: 0.5, y: 0.25, w: 0.5, h: 0.5 });
  s5.addText("C2: 优化输入生成器（数值分类 + 维度间关联）", {
    x: 1.1, y: 0.25, w: 8.4, h: 0.55,
    fontSize: 28, fontFace: "Calibri", color: C.darkText, bold: true, valign: "middle",
  });

  s5.addShape(pres.shapes.RECTANGLE, {
    x: 2.0, y: 1.8, w: 6.0, h: 2.0,
    fill: { color: C.white }, rectRadius: 0.12, shadow: makeShadow(),
  });
  s5.addText("按 IEEE 754 数值分类生成浮点值，维度间保留关联", {
    x: 2.2, y: 1.9, w: 5.6, h: 1.0,
    fontSize: 16, fontFace: "Calibri", color: C.darkText, align: "center", lineSpacingMultiple: 1.3,
  });
  s5.addText("（待补充）", {
    x: 2.2, y: 3.0, w: 5.6, h: 0.6,
    fontSize: 14, fontFace: "Calibri", color: C.midText, align: "center",
  });

  // ================================================================
  // P5 — C3: 目标驱动求解
  // ================================================================
  let s6 = pres.addSlide();
  s6.background = { color: C.cream };

  s6.addImage({ data: icons.crosshair, x: 0.5, y: 0.25, w: 0.5, h: 0.5 });
  s6.addText("C3: 目标驱动求解", {
    x: 1.1, y: 0.25, w: 8.4, h: 0.55,
    fontSize: 28, fontFace: "Calibri", color: C.darkText, bold: true, valign: "middle",
  });

  // Problem — top half
  s6.addShape(pres.shapes.RECTANGLE, {
    x: 0.5, y: 1.1, w: 9.0, h: 1.9,
    fill: { color: C.white }, shadow: makeShadow(),
  });
  s6.addText("CoverMe 的问题", {
    x: 0.7, y: 1.2, w: 8.6, h: 0.4,
    fontSize: 17, fontFace: "Calibri", color: C.red, bold: true,
  });
  s6.addText(
    "优化器没有固定目标：每次评估返回路径上最后一个未覆盖分支。目标分支在评估间可能漂移 → 优化器无法向单个约束收敛。",
    {
      x: 0.7, y: 1.7, w: 8.6, h: 1.1,
      fontSize: 14, fontFace: "Calibri", color: C.darkText, lineSpacingMultiple: 1.3,
    }
  );

  // Approach — bottom left
  s6.addShape(pres.shapes.RECTANGLE, {
    x: 0.5, y: 3.2, w: 4.5, h: 2.2,
    fill: { color: C.white }, shadow: makeShadow(),
  });
  s6.addText("我们的方法", {
    x: 0.7, y: 3.3, w: 4.1, h: 0.4,
    fontSize: 17, fontFace: "Calibri", color: C.accentDark, bold: true,
  });
  s6.addText(
    "进入求解前固定一个覆盖目标（单个未覆盖叶节点）。每次评估的目标覆盖差距指向同一目标 → 优化器可收敛。",
    {
      x: 0.7, y: 3.8, w: 4.1, h: 1.4,
      fontSize: 14, fontFace: "Calibri", color: C.darkText, lineSpacingMultiple: 1.3,
    }
  );

  // Visual comparison — bottom right
  s6.addShape(pres.shapes.RECTANGLE, {
    x: 5.2, y: 3.2, w: 4.3, h: 2.2,
    fill: { color: C.darkPanel }, rectRadius: 0.1, shadow: makeShadow(),
  });
  s6.addText("无目标：漂移", {
    x: 5.4, y: 3.35, w: 3.9, h: 0.35,
    fontSize: 14, fontFace: "Calibri", color: C.red, bold: true,
  });
  s6.addShape(pres.shapes.LINE, {
    x: 5.8, y: 3.9, w: 3.0, h: 0,
    line: { color: C.red, width: 2, dashType: "dash" },
  });
  s6.addText("← → ← 漂移", {
    x: 6.0, y: 4.05, w: 2.6, h: 0.35,
    fontSize: 12, fontFace: "Calibri", color: C.lightText, align: "center",
  });
  s6.addText("有目标：收敛", {
    x: 5.4, y: 4.45, w: 3.9, h: 0.35,
    fontSize: 14, fontFace: "Calibri", color: C.mint, bold: true,
  });
  s6.addShape(pres.shapes.LINE, {
    x: 5.8, y: 5.0, w: 2.5, h: 0,
    line: { color: C.mint, width: 2 },
  });
  s6.addText("→ 目标 ✓", {
    x: 6.0, y: 5.05, w: 2.6, h: 0.35,
    fontSize: 12, fontFace: "Calibri", color: C.mint, align: "center", bold: true,
  });

  // ================================================================
  // P6 — C4: 建立分支森林模型与定义目标覆盖差距
  // ================================================================
  let s7 = pres.addSlide();
  s7.background = { color: C.cream };

  s7.addImage({ data: icons.tree, x: 0.5, y: 0.25, w: 0.5, h: 0.5 });
  s7.addText("C4: 建立分支森林模型与定义目标覆盖差距", {
    x: 1.1, y: 0.25, w: 8.4, h: 0.55,
    fontSize: 26, fontFace: "Calibri", color: C.darkText, bold: true, valign: "middle",
  });

  // Left: explanation
  s7.addShape(pres.shapes.RECTANGLE, {
    x: 0.5, y: 1.1, w: 4.8, h: 4.2,
    fill: { color: C.white }, shadow: makeShadow(),
  });
  s7.addText("建立分支森林模型", {
    x: 0.7, y: 1.2, w: 4.4, h: 0.45,
    fontSize: 16, fontFace: "Calibri", color: C.accentDark, bold: true,
  });

  const forestPoints = [
    "每个节点 = (条件, 真值方向)",
    "叶节点 = 覆盖目标",
    "输入执行 → 森林中留下路径",
    "分岔节点 = 路径上离覆盖目标最近的节点",
    "目标覆盖差距 = (额外条件数, 条件翻转距)",
    "  额外条件数 = 覆盖目标比分岔节点深入的层数",
    "  条件翻转距 = 在分岔节点处翻转分支判断所需的值差距",
  ];
  forestPoints.forEach((txt, i) => {
    const isIndented = txt.startsWith("  ");
    s7.addText(txt, {
      x: isIndented ? 1.0 : 0.75, y: 1.8 + i * 0.42, w: isIndented ? 4.05 : 4.3, h: 0.38,
      fontSize: 12.5, fontFace: "Calibri", color: isIndented ? C.midText : C.darkText,
    });
  });
  s7.addText("量化了「当前输入离覆盖目标还差多远」", {
    x: 0.75, y: 4.85, w: 4.3, h: 0.35,
    fontSize: 12, fontFace: "Calibri", color: C.midText, italic: true,
  });

  // Right: Code + Tree + Example
  s7.addShape(pres.shapes.RECTANGLE, {
    x: 5.5, y: 1.1, w: 4.0, h: 4.2,
    fill: { color: C.darkPanel }, rectRadius: 0.1, shadow: makeShadow(),
  });

  s7.addText("代码 → 森林", {
    x: 5.7, y: 1.15, w: 3.6, h: 0.3,
    fontSize: 14, fontFace: "Calibri", color: C.mint, bold: true, align: "center",
  });

  // Code (no ①②)
  s7.addText("if (x > 0.5) {\n  if (y < 1e-3) L1\n  else L2\n} else L3", {
    x: 5.8, y: 1.5, w: 3.4, h: 0.85,
    fontSize: 11, fontFace: "Consolas", color: C.lightMint, lineSpacingMultiple: 1.15,
  });

// ── Tree diagram ──
  // Two subtrees side by side, nodes auto-width, all LINE positive w/h.
  // Left subtree: (x>0.5,T) → (y<1e-3,T) → L1★ / (y<1e-3,F) → L2
  // Right subtree: (x>0.5,F) → L3

  // === Left subtree ===
  // (x>0.5,T) — row 0
  s7.addShape(pres.shapes.RECTANGLE, {
    x: 5.95, y: 2.55, w: 1.1, h: 0.26,
    fill: { color: C.midBlue }, rectRadius: 0.06,
  });
  s7.addText("(x>0.5,T)", {
    x: 5.95, y: 2.55, w: 1.1, h: 0.26,
    fontSize: 9, fontFace: "Calibri", color: C.white, bold: true, align: "center", valign: "middle",
  });

  // stem down from (x>0.5,T) center = 6.5
  s7.addShape(pres.shapes.LINE, { x: 6.5, y: 2.81, w: 0, h: 0.2, line: { color: C.lightMint, width: 1.2 } });

  // horizontal bar at y=3.01
  s7.addShape(pres.shapes.LINE, { x: 6.0, y: 3.01, w: 1.7, h: 0, line: { color: C.lightMint, width: 1.2 } });

  // left drop to (y<1e-3,T)
  s7.addShape(pres.shapes.LINE, { x: 6.0, y: 3.01, w: 0, h: 0.2, line: { color: C.lightMint, width: 1.2 } });
  // right drop to (y<1e-3,F)
  s7.addShape(pres.shapes.LINE, { x: 7.7, y: 3.01, w: 0, h: 0.2, line: { color: C.lightMint, width: 1.2 } });

  // (y<1e-3,T) — row 1 left
  s7.addShape(pres.shapes.RECTANGLE, {
    x: 5.4, y: 3.21, w: 1.2, h: 0.26,
    fill: { color: C.midBlue }, rectRadius: 0.06,
  });
  s7.addText("(y<1e-3,T)", {
    x: 5.4, y: 3.21, w: 1.2, h: 0.26,
    fontSize: 9, fontFace: "Calibri", color: C.white, bold: true, align: "center", valign: "middle",
  });

  // (y<1e-3,F) — row 1 right, mint for fork node
  s7.addShape(pres.shapes.RECTANGLE, {
    x: 7.1, y: 3.21, w: 1.2, h: 0.26,
    fill: { color: C.mint }, rectRadius: 0.06,
  });
  s7.addText("(y<1e-3,F)", {
    x: 7.1, y: 3.21, w: 1.2, h: 0.26,
    fontSize: 9, fontFace: "Calibri", color: C.darkPanel, bold: true, align: "center", valign: "middle",
  });

  // "← 分岔节点" label above (y<1e-3,F)
  s7.addText("← 分岔节点", {
    x: 8.35, y: 3.23, w: 0.95, h: 0.22,
    fontSize: 8, fontFace: "Calibri", color: C.mint, valign: "middle",
  });

  // stems to leaf row
  s7.addShape(pres.shapes.LINE, { x: 6.0, y: 3.47, w: 0, h: 0.25, line: { color: C.lightMint, width: 1.2 } });
  s7.addShape(pres.shapes.LINE, { x: 7.7, y: 3.47, w: 0, h: 0.25, line: { color: C.lightMint, width: 1.2 } });

  // L1★ — leaf row, mint highlight
  s7.addShape(pres.shapes.RECTANGLE, {
    x: 5.75, y: 3.72, w: 0.5, h: 0.22,
    fill: { color: C.mint }, rectRadius: 0.04,
  });
  s7.addText("L1 ★", {
    x: 5.75, y: 3.72, w: 0.5, h: 0.22,
    fontSize: 9, fontFace: "Calibri", color: C.darkPanel, bold: true, align: "center", valign: "middle",
  });

  // L2 — leaf row
  s7.addShape(pres.shapes.RECTANGLE, {
    x: 7.45, y: 3.72, w: 0.5, h: 0.22,
    fill: { color: C.midBlue }, rectRadius: 0.04,
  });
  s7.addText("L2", {
    x: 7.45, y: 3.72, w: 0.5, h: 0.22,
    fontSize: 9, fontFace: "Calibri", color: C.white, align: "center", valign: "middle",
  });

  // === Right subtree ===
  // (x>0.5,F) — row 0
  s7.addShape(pres.shapes.RECTANGLE, {
    x: 8.55, y: 2.55, w: 1.1, h: 0.26,
    fill: { color: C.midBlue }, rectRadius: 0.06,
  });
  s7.addText("(x>0.5,F)", {
    x: 8.55, y: 2.55, w: 1.1, h: 0.26,
    fontSize: 9, fontFace: "Calibri", color: C.white, bold: true, align: "center", valign: "middle",
  });

  // stem down to L3
  s7.addShape(pres.shapes.LINE, { x: 9.1, y: 2.81, w: 0, h: 0.9, line: { color: C.lightMint, width: 1.2 } });

  // L3 — leaf
  s7.addShape(pres.shapes.RECTANGLE, {
    x: 8.85, y: 3.71, w: 0.5, h: 0.22,
    fill: { color: C.midBlue }, rectRadius: 0.04,
  });
  s7.addText("L3", {
    x: 8.85, y: 3.71, w: 0.5, h: 0.22,
    fontSize: 9, fontFace: "Calibri", color: C.white, align: "center", valign: "middle",
  });

  // Calculation example
  s7.addText("x=0.6, y=0.005 → 沿路径到达 L2\n覆盖目标: L1\n分岔节点: (y<1e-3)\n目标覆盖差距 = (额外条件数=0, 条件翻转距=0.004)", {
    x: 5.7, y: 4.1, w: 3.6, h: 1.0,
    fontSize: 10, fontFace: "Calibri", color: C.lightMint, lineSpacingMultiple: 1.25,
  });
  s7.addText("(x>0.5,T)", {
    x: 5.95, y: 2.5, w: 1.4, h: 0.28,
    fontSize: 9.5, fontFace: "Calibri", color: C.white, bold: true, align: "center", valign: "middle",
  });

  // (x>0.5,F)
  s7.addShape(pres.shapes.RECTANGLE, {
    x: 8.1, y: 2.5, w: 1.4, h: 0.28,
    fill: { color: C.midBlue }, rectRadius: 0.06,
  });
  s7.addText("(x>0.5,F)", {
    x: 8.1, y: 2.5, w: 1.4, h: 0.28,
    fontSize: 9.5, fontFace: "Calibri", color: C.white, bold: true, align: "center", valign: "middle",
  });

  // Connector: (x>0.5,T) → children
  // vertical drop from parent center
  s7.addShape(pres.shapes.LINE, { x: 6.65, y: 2.78, w: 0, h: 0.12, line: { color: C.lightMint, width: 1.2 } });
  // horizontal bar
  s7.addShape(pres.shapes.LINE, { x: 6.4, y: 2.9, w: 1.65, h: 0, line: { color: C.lightMint, width: 1.2 } });
  // left drop to (y<1e-3,T)
  s7.addShape(pres.shapes.LINE, { x: 6.4, y: 2.9, w: 0, h: 0.2, line: { color: C.lightMint, width: 1.2 } });
  // right drop to (y<1e-3,F)
  s7.addShape(pres.shapes.LINE, { x: 8.05, y: 2.9, w: 0, h: 0.2, line: { color: C.lightMint, width: 1.2 } });

  // Connector: (x>0.5,F) → L3
  s7.addShape(pres.shapes.LINE, { x: 8.8, y: 2.78, w: 0, h: 0.62, line: { color: C.lightMint, width: 1.2 } });

  // Row 1: inner nodes + L3
  // (y<1e-3,T)
  s7.addShape(pres.shapes.RECTANGLE, {
    x: 5.65, y: 3.1, w: 1.5, h: 0.28,
    fill: { color: C.midBlue }, rectRadius: 0.06,
  });
  s7.addText("(y<1e-3,T)", {
    x: 5.65, y: 3.1, w: 1.5, h: 0.28,
    fontSize: 9.5, fontFace: "Calibri", color: C.white, bold: true, align: "center", valign: "middle",
  });

  // (y<1e-3,F) — fork node (mint highlight)
  s7.addShape(pres.shapes.RECTANGLE, {
    x: 7.3, y: 3.1, w: 1.5, h: 0.28,
    fill: { color: C.mint }, rectRadius: 0.06,
  });
  s7.addText("(y<1e-3,F)", {
    x: 7.3, y: 3.1, w: 1.5, h: 0.28,
    fontSize: 9.5, fontFace: "Calibri", color: C.darkPanel, bold: true, align: "center", valign: "middle",
  });

  // L3
  s7.addShape(pres.shapes.RECTANGLE, {
    x: 8.55, y: 3.4, w: 0.5, h: 0.24,
    fill: { color: C.midBlue }, rectRadius: 0.04,
  });
  s7.addText("L3", {
    x: 8.55, y: 3.4, w: 0.5, h: 0.24,
    fontSize: 10, fontFace: "Calibri", color: C.white, align: "center", valign: "middle",
  });

  // "分岔节点" label below fork node
  s7.addText("← 分岔节点", {
    x: 8.85, y: 3.13, w: 0.65, h: 0.22,
    fontSize: 8.5, fontFace: "Calibri", color: C.mint, valign: "middle",
  });

  // Connector: (y<1e-3,T) → L1★
  s7.addShape(pres.shapes.LINE, { x: 6.4, y: 3.38, w: 0, h: 0.32, line: { color: C.lightMint, width: 1.2 } });
  // Connector: (y<1e-3,F) → L2
  s7.addShape(pres.shapes.LINE, { x: 8.05, y: 3.38, w: 0, h: 0.32, line: { color: C.lightMint, width: 1.2 } });

  // Row 2: leaf nodes
  // L1 ★ (target, mint)
  s7.addShape(pres.shapes.RECTANGLE, {
    x: 6.1, y: 3.7, w: 0.6, h: 0.24,
    fill: { color: C.mint }, rectRadius: 0.04,
  });
  s7.addText("L1 ★", {
    x: 6.1, y: 3.7, w: 0.6, h: 0.24,
    fontSize: 10, fontFace: "Calibri", color: C.darkPanel, bold: true, align: "center", valign: "middle",
  });

  // L2
  s7.addShape(pres.shapes.RECTANGLE, {
    x: 7.8, y: 3.7, w: 0.45, h: 0.24,
    fill: { color: C.midBlue }, rectRadius: 0.04,
  });
  s7.addText("L2", {
    x: 7.8, y: 3.7, w: 0.45, h: 0.24,
    fontSize: 10, fontFace: "Calibri", color: C.white, align: "center", valign: "middle",
  });

  // Calculation example (using new terminology)
  s7.addText("x=0.6, y=0.005 → 沿路径到达 L2\n覆盖目标: L1\n分岔节点: (y<1e-3)\n目标覆盖差距 = (额外条件数=0, 条件翻转距=0.004)", {
    x: 5.7, y: 4.15, w: 3.6, h: 1.0,
    fontSize: 10.5, fontFace: "Calibri", color: C.lightMint, bold: true, lineSpacingMultiple: 1.2,
  });

  // ================================================================
  // P7 — C5: ULP 级精修 — 占位页
  // ================================================================
  let s8 = pres.addSlide();
  s8.background = { color: C.cream };

  s8.addImage({ data: icons.microscope, x: 0.5, y: 0.25, w: 0.5, h: 0.5 });
  s8.addText("C5: 突破求解器精度局限的 ULP 级精修策略", {
    x: 1.1, y: 0.25, w: 8.4, h: 0.55,
    fontSize: 28, fontFace: "Calibri", color: C.darkText, bold: true, valign: "middle",
  });

  s8.addShape(pres.shapes.RECTANGLE, {
    x: 2.0, y: 1.8, w: 6.0, h: 2.3,
    fill: { color: C.white }, rectRadius: 0.12, shadow: makeShadow(),
  });
  s8.addText("当求解器精度不足以覆盖目标分支时，通过 ULP 级精修策略突破精度局限", {
    x: 2.2, y: 1.9, w: 5.6, h: 1.0,
    fontSize: 15, fontFace: "Calibri", color: C.darkText, align: "center", lineSpacingMultiple: 1.3,
  });
  s8.addText("ULP (Unit in the Last Place)：浮点数可表示的最小精度差", {
    x: 2.2, y: 2.95, w: 5.6, h: 0.45,
    fontSize: 12, fontFace: "Calibri", color: C.midText, align: "center",
  });
  s8.addText("（待补充）", {
    x: 2.2, y: 3.5, w: 5.6, h: 0.5,
    fontSize: 14, fontFace: "Calibri", color: C.midText, align: "center",
  });

  // ================================================================
  // P8 — C6: 自适应生成/求解时间分配
  // ================================================================
  let s9 = pres.addSlide();
  s9.background = { color: C.cream };

  s9.addImage({ data: icons.balance, x: 0.5, y: 0.25, w: 0.5, h: 0.5 });
  s9.addText("C6: 自适应生成/求解时间分配", {
    x: 1.1, y: 0.25, w: 8.4, h: 0.55,
    fontSize: 28, fontFace: "Calibri", color: C.darkText, bold: true, valign: "middle",
  });

  // Top: explanation
  s9.addShape(pres.shapes.RECTANGLE, {
    x: 0.5, y: 1.1, w: 9.0, h: 1.6,
    fill: { color: C.white }, shadow: makeShadow(),
  });
  s9.addText("为什么需要自适应？", {
    x: 0.7, y: 1.2, w: 8.6, h: 0.4,
    fontSize: 17, fontFace: "Calibri", color: C.accentDark, bold: true,
  });
  s9.addText("不同程序需要不同的生成/求解比例。固定分配不全局最优：有的程序需要更多生成种子，有的需要更多求解时间。同一程序在不同覆盖阶段需要的生成/求解比例也可能不同。", {
    x: 0.7, y: 1.6, w: 8.6, h: 0.9,
    fontSize: 14, fontFace: "Calibri", color: C.darkText, lineSpacingMultiple: 1.25,
  });

  // A/B mechanism — simplified
  s9.addText("A/B 实验机制", {
    x: 0.7, y: 2.95, w: 4.3, h: 0.35,
    fontSize: 15, fontFace: "Calibri", color: C.accentDark, bold: true,
  });
  const abPoints = [
    "每两轮：运行当前方案(A)与候选方案(B)",
    "若 B 更优则发布新方案",
    "步长自适应调整",
  ];
  abPoints.forEach((txt, i) => {
    s9.addText([
      { text: "• ", options: { color: C.accent, bold: true, fontSize: 13 } },
      { text: txt, options: { color: C.darkText, fontSize: 13 } },
    ], {
      x: 0.7, y: 3.35 + i * 0.45, w: 4.5, h: 0.4,
      fontFace: "Calibri",
    });
  });

  // Right chart area
  s9.addShape(pres.shapes.RECTANGLE, {
    x: 5.5, y: 2.85, w: 4.0, h: 2.45,
    fill: { color: C.darkPanel }, rectRadius: 0.1, shadow: makeShadow(),
  });
  s9.addText("生成/求解比例随轮次变化", {
    x: 5.7, y: 2.95, w: 3.6, h: 0.3,
    fontSize: 12, fontFace: "Calibri", color: C.mint, bold: true, align: "center",
  });

  // Legend clearly placed inside panel at top
  s9.addShape(pres.shapes.RECTANGLE, { x: 5.85, y: 3.35, w: 0.25, h: 0.2, fill: { color: C.mint } });
  s9.addText("生成", { x: 6.15, y: 3.3, w: 0.8, h: 0.3, fontSize: 10, fontFace: "Calibri", color: C.mint });
  s9.addShape(pres.shapes.RECTANGLE, { x: 7.1, y: 3.35, w: 0.25, h: 0.2, fill: { color: C.midBlue } });
  s9.addText("求解", { x: 7.4, y: 3.3, w: 0.8, h: 0.3, fontSize: 10, fontFace: "Calibri", color: C.midBlue });

  const rounds = [
    { gen: 60, slv: 30 }, { gen: 55, slv: 35 }, { gen: 50, slv: 40 }, { gen: 50, slv: 40 },
    { gen: 45, slv: 45 }, { gen: 45, slv: 45 }, { gen: 40, slv: 50 }, { gen: 40, slv: 50 },
    { gen: 45, slv: 45 }, { gen: 45, slv: 45 },
  ];
  const barBaseY = 4.85;
  const barH = 1.4;
  const barW = 0.28;
  const barStartX = 5.8;
  const barGap = 0.07;

  rounds.forEach((r, i) => {
    const bx = barStartX + i * (barW + barGap);
    const genH = barH * r.gen / 100;
    const slvH = barH * r.slv / 100;
    s9.addShape(pres.shapes.RECTANGLE, { x: bx, y: barBaseY - genH, w: barW, h: genH, fill: { color: C.mint } });
    s9.addShape(pres.shapes.RECTANGLE, { x: bx, y: barBaseY - genH - slvH, w: barW, h: slvH, fill: { color: C.midBlue } });
  });
  s9.addText("轮次 →", { x: 5.8, y: 4.92, w: 3.5, h: 0.3, fontSize: 10, fontFace: "Calibri", color: C.lightText, align: "center" });

  // ================================================================
  // P9 — C7: 轮次（生成+求解）并发架构
  // ================================================================
  let s10 = pres.addSlide();
  s10.background = { color: C.cream };

  s10.addImage({ data: icons.server, x: 0.5, y: 0.25, w: 0.5, h: 0.5 });
  s10.addText("C7: 轮次（生成+求解）并发架构", {
    x: 1.1, y: 0.25, w: 8.4, h: 0.55,
    fontSize: 28, fontFace: "Calibri", color: C.darkText, bold: true, valign: "middle",
  });

  // Problem card
  s10.addShape(pres.shapes.RECTANGLE, {
    x: 0.5, y: 1.1, w: 4.3, h: 2.0,
    fill: { color: C.white }, shadow: makeShadow(),
  });
  s10.addText("朴素并发的问题", {
    x: 0.7, y: 1.2, w: 3.9, h: 0.4,
    fontSize: 15, fontFace: "Calibri", color: C.red, bold: true,
  });
  s10.addText(
    "按任务角色分离进程（生成进程 vs 求解进程）→ 共享优先队列 → 每次生成评估都写入队列 → 高频数据竞争。",
    {
      x: 0.7, y: 1.65, w: 3.9, h: 1.2,
      fontSize: 13, fontFace: "Calibri", color: C.darkText, lineSpacingMultiple: 1.25,
    }
  );

  // Solution card
  s10.addShape(pres.shapes.RECTANGLE, {
    x: 5.2, y: 1.1, w: 4.3, h: 2.0,
    fill: { color: C.white }, shadow: makeShadow(),
  });
  s10.addText("我们的设计", {
    x: 5.4, y: 1.2, w: 3.9, h: 0.4,
    fontSize: 15, fontFace: "Calibri", color: C.accent, bold: true,
  });
  s10.addText(
    "每个进程执行完整轮次（生成+求解），按每轮次开头读到的最新分配方案运行。仅 P0 管理分配实验并发布方案。共享状态通过 rw-lock 保护，读写操作极少。",
    {
      x: 5.4, y: 1.55, w: 3.9, h: 1.35,
      fontSize: 13, fontFace: "Calibri", color: C.darkText, lineSpacingMultiple: 1.2,
    }
  );

  // Architecture diagram
  s10.addShape(pres.shapes.RECTANGLE, {
    x: 0.5, y: 3.35, w: 9.0, h: 2.0,
    fill: { color: C.darkPanel }, rectRadius: 0.1, shadow: makeShadow(),
  });
  s10.addShape(pres.shapes.RECTANGLE, {
    x: 3.3, y: 3.55, w: 3.4, h: 0.6,
    fill: { color: C.mint }, rectRadius: 0.06,
  });
  s10.addText("P0: 分配实验管理", {
    x: 3.3, y: 3.55, w: 3.4, h: 0.6,
    fontSize: 12, fontFace: "Calibri", color: C.darkPanel, bold: true, align: "center", valign: "middle",
  });
  s10.addShape(pres.shapes.RECTANGLE, {
    x: 2.8, y: 4.3, w: 4.4, h: 0.45,
    fill: { color: C.midBlue }, rectRadius: 0.04,
  });
  s10.addText("共享状态 (rw-lock): 全局覆盖情况、分配方案等", {
    x: 2.8, y: 4.3, w: 4.4, h: 0.45,
    fontSize: 10.5, fontFace: "Calibri", color: C.white, align: "center", valign: "middle",
  });
  s10.addShape(pres.shapes.RECTANGLE, { x: 0.7, y: 4.95, w: 2.5, h: 0.35, fill: { color: C.accent }, rectRadius: 0.04 });
  s10.addText("Worker 1: 完整轮次", { x: 0.7, y: 4.95, w: 2.5, h: 0.35, fontSize: 10.5, fontFace: "Calibri", color: C.white, align: "center", valign: "middle" });
  s10.addShape(pres.shapes.RECTANGLE, { x: 3.75, y: 4.95, w: 2.5, h: 0.35, fill: { color: C.accent }, rectRadius: 0.04 });
  s10.addText("Worker 2: 完整轮次", { x: 3.75, y: 4.95, w: 2.5, h: 0.35, fontSize: 10.5, fontFace: "Calibri", color: C.white, align: "center", valign: "middle" });
  s10.addShape(pres.shapes.RECTANGLE, { x: 6.8, y: 4.95, w: 2.5, h: 0.35, fill: { color: C.accent }, rectRadius: 0.04 });
  s10.addText("Worker N: 完整轮次", { x: 6.8, y: 4.95, w: 2.5, h: 0.35, fontSize: 10.5, fontFace: "Calibri", color: C.white, align: "center", valign: "middle" });

  // ================================================================
  // P10 — 占位页：具体实现 (dark)
  // ================================================================
  let s11 = pres.addSlide();
  s11.background = { color: C.darkBlue };

  s11.addShape(pres.shapes.RECTANGLE, {
    x: 2.0, y: 1.8, w: 6.0, h: 2.0,
    fill: { color: C.midBlue }, rectRadius: 0.12, shadow: makeShadow(),
  });
  s11.addText("各贡献点的具体实现", {
    x: 2.0, y: 1.8, w: 6.0, h: 1.2,
    fontSize: 32, fontFace: "Calibri", color: C.white, bold: true, align: "center", valign: "bottom",
  });
  s11.addText("（待补充）", {
    x: 2.0, y: 3.0, w: 6.0, h: 0.6,
    fontSize: 16, fontFace: "Calibri", color: C.lightMint, align: "center", valign: "top",
  });

  // ================================================================
  // P11 — 占位页：实验效果 (light)
  // ================================================================
  let s12 = pres.addSlide();
  s12.background = { color: C.cream };

  s12.addShape(pres.shapes.RECTANGLE, {
    x: 2.0, y: 1.8, w: 6.0, h: 2.0,
    fill: { color: C.white }, rectRadius: 0.12, shadow: makeShadow(),
  });
  s12.addText("实验效果", {
    x: 2.0, y: 1.8, w: 6.0, h: 1.2,
    fontSize: 32, fontFace: "Calibri", color: C.darkText, bold: true, align: "center", valign: "bottom",
  });
  s12.addText("（待补充）", {
    x: 2.0, y: 3.0, w: 6.0, h: 0.6,
    fontSize: 16, fontFace: "Calibri", color: C.midText, align: "center", valign: "top",
  });

  // ================================================================
  // P12 — 总结 (dark) — no core insight banner
  // ================================================================
  let s13 = pres.addSlide();
  s13.background = { color: C.darkBlue };

  s13.addText("总结", {
    x: 0.5, y: 0.3, w: 9.0, h: 0.65,
    fontSize: 32, fontFace: "Calibri", color: C.white, bold: true,
  });

  // Seven contributions — no core insight banner
  const contributions = [
    ["C1", "生成与求解分离 + 基于质量评估的种子选择"],
    ["C2", "优化输入生成器（数值分类 + 维度间关联）"],
    ["C3", "目标驱动求解：固定覆盖目标使优化器收敛"],
    ["C4", "建立分支森林模型与定义目标覆盖差距"],
    ["C5", "突破求解器精度局限的 ULP 级精修策略"],
    ["C6", "自适应生成/求解时间分配"],
    ["C7", "轮次（生成+求解）并发架构，消除高频共享竞争"],
  ];

  contributions.forEach((c, i) => {
    const cy = 1.2 + i * 0.55;
    s13.addShape(pres.shapes.RECTANGLE, {
      x: 0.5, y: cy, w: 0.65, h: 0.45,
      fill: { color: C.mint }, rectRadius: 0.04,
    });
    s13.addText(c[0], {
      x: 0.5, y: cy, w: 0.65, h: 0.45,
      fontSize: 14, fontFace: "Calibri", color: C.darkPanel, bold: true,
      align: "center", valign: "middle",
    });
    s13.addText(c[1], {
      x: 1.35, y: cy, w: 8.0, h: 0.45,
      fontSize: 15, fontFace: "Calibri", color: C.white, valign: "middle",
    });
  });

  // ================================================================
  // Write file
  // ================================================================
  const outPath = "/home/wuyunxiang/cover-allocate-select/presentation/CAS_project_introduction.pptx";
  await pres.writeFile({ fileName: outPath });
  console.log("Saved to: " + outPath);
}

main().catch((err) => {
  console.error("Error:", err);
  process.exit(1);
});