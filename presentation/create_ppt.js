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
  pres.title = "CAS: \u8986\u76d6\u7387\u5bfc\u5411\u7684\u6d6e\u70b9\u8f93\u5165\u9009\u62e9";

  // ================================================================
  // P1 \u2014 \u95ee\u9898\u5b9a\u4e49 (dark) \u2014 \u5d4c\u5957\u5206\u652f\u4ee3\u7801\u793a\u4f8b + \u8bf4\u660e
  // ================================================================
  let s1 = pres.addSlide();
  s1.background = { color: C.darkBlue };

  s1.addText("\u6d6e\u70b9\u51fd\u6570\u7684\u5206\u652f\u8986\u76d6\u95ee\u9898", {
    x: 0.5, y: 0.3, w: 9.0, h: 0.6,
    fontSize: 32, fontFace: "Calibri", color: C.white, bold: true,
  });

  // Left: code example in dark panel
  s1.addShape(pres.shapes.RECTANGLE, {
    x: 0.5, y: 1.1, w: 4.5, h: 3.4,
    fill: { color: C.darkPanel }, rectRadius: 0.1, shadow: makeShadow(),
  });
  s1.addText("\u4ee3\u7801\u793a\u4f8b", {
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
  s1.addText("\u5206\u652f\u6761\u4ef6\u5d4c\u5957 \u2192 \u8def\u5f84\u4f9d\u8d56", {
    x: 5.4, y: 1.2, w: 3.9, h: 0.6,
    fontSize: 18, fontFace: "Calibri", color: C.mint, bold: true,
  });
  s1.addText(
    "\u5185\u5c42\u5206\u652f\u7684\u53ef\u8fbe\u6027\u53d6\u51b3\u4e8e\u5916\u5c42\u6761\u4ef6\n\n\u4f8b\u5982\uff1a\u8fbe\u5230\u201cy < 1e-3\u201d\u9700\u8981\u5148\u6ee1\u8db3\u201cx > 0.5\u201d\n\n\u8981\u540c\u65f6\u6ee1\u8db3\u591a\u4e2a\u6761\u4ef6\n\u2192 \u968f\u673a\u91c7\u6837\u96be\u4ee5\u547d\u4e2d",
    {
      x: 5.4, y: 1.9, w: 3.9, h: 2.2,
      fontSize: 14, fontFace: "Calibri", color: C.lightMint, lineSpacingMultiple: 1.35,
    }
  );

  // ================================================================
  // P2 \u2014 \u8d21\u732e\u70b9\u603b\u89c8 (light)
  // ================================================================
  let s2 = pres.addSlide();
  s2.background = { color: C.cream };

  s2.addText("\u8d21\u732e\u70b9\u603b\u89c8", {
    x: 0.5, y: 0.3, w: 9.0, h: 0.6,
    fontSize: 32, fontFace: "Calibri", color: C.darkText, bold: true,
  });

  // Top-level: C1
  s2.addShape(pres.shapes.RECTANGLE, {
    x: 2.5, y: 1.15, w: 5.0, h: 0.7,
    fill: { color: C.darkBlue }, rectRadius: 0.08, shadow: makeShadow(),
  });
  s2.addText("C1: \u751f\u6210\u4e0e\u6c42\u89e3\u5206\u79bb \u2014 \u57fa\u4e8e\u8d28\u91cf\u8bc4\u4f30\u7684\u79cd\u5b50\u9009\u62e9", {
    x: 2.5, y: 1.15, w: 5.0, h: 0.7,
    fontSize: 15, fontFace: "Calibri", color: C.white, bold: true, align: "center", valign: "middle",
  });

  // Three branches
  const branches = [
    { label: "\u751f\u6210\u7aef", color: C.midBlue, x: 0.5, y: 2.3, items: ["C2: \u5206\u7c7b\u8bed\u4e49\u503c + \u7ef4\u5ea6\u95f4\u5173\u8054"] },
    { label: "\u6c42\u89e3\u7aef", color: C.teal, x: 3.6, y: 2.3, items: [
      "C3: \u76ee\u6807\u9a71\u52a8\u6c42\u89e3",
      "C4: \u5206\u652f\u68ee\u6797\u4e0e\u5206\u53c9\u70b9\u8ddd\u79bb\u5ea6\u91cf",
      "C5: ULP \u7ea7\u7cbe\u4fee"
    ]},
    { label: "\u7cfb\u7edf\u5c42", color: C.accent, x: 6.7, y: 2.3, items: [
      "C6: \u81ea\u9002\u5e94\u65f6\u95f4\u5206\u914d",
      "C7: \u8f6e\u6b21(\u751f\u6210+\u6c42\u89e3)\u5e76\u53d1\u67b6\u6784"
    ]},
  ];

  s2.addShape(pres.shapes.LINE, { x: 5.0, y: 1.85, w: 0, h: 0.45, line: { color: C.midText, width: 1.5 } });
  s2.addShape(pres.shapes.LINE, { x: 2.0, y: 2.3, w: 3.0, h: 0, line: { color: C.midText, width: 1.5 } });
  s2.addShape(pres.shapes.LINE, { x: 5.0, y: 2.3, w: 3.2, h: 0, line: { color: C.midText, width: 1.5 } });

  branches.forEach((br) => {
    s2.addShape(pres.shapes.RECTANGLE, {
      x: br.x, y: br.y, w: 2.8, h: 0.45,
      fill: { color: br.color }, rectRadius: 0.06,
    });
    s2.addText(br.label, {
      x: br.x, y: br.y, w: 2.8, h: 0.45,
      fontSize: 14, fontFace: "Calibri", color: C.white, bold: true, align: "center", valign: "middle",
    });
    br.items.forEach((item, j) => {
      const iy = br.y + 0.6 + j * 0.65;
      s2.addShape(pres.shapes.RECTANGLE, {
        x: br.x + 0.1, y: iy, w: 2.6, h: 0.55,
        fill: { color: C.white }, rectRadius: 0.06, shadow: makeShadow(),
      });
      s2.addText(item, {
        x: br.x + 0.2, y: iy, w: 2.4, h: 0.55,
        fontSize: 12, fontFace: "Calibri", color: C.darkText, valign: "middle",
      });
    });
  });

  // ================================================================
  // P3 \u2014 C1: \u751f\u6210\u4e0e\u6c42\u89e3\u5206\u79bb
  // ================================================================
  let s3 = pres.addSlide();
  s3.background = { color: C.cream };

  s3.addImage({ data: icons.branchMint, x: 0.5, y: 0.25, w: 0.5, h: 0.5 });
  s3.addText("C1: \u751f\u6210\u4e0e\u6c42\u89e3\u5206\u79bb", {
    x: 1.1, y: 0.25, w: 8.4, h: 0.55,
    fontSize: 28, fontFace: "Calibri", color: C.darkText, bold: true, valign: "middle",
  });

  // Problem card
  s3.addShape(pres.shapes.RECTANGLE, {
    x: 0.5, y: 1.1, w: 9.0, h: 1.8,
    fill: { color: C.white }, shadow: makeShadow(),
  });
  s3.addText("CoverMe \u7684\u95ee\u9898", {
    x: 0.7, y: 1.2, w: 8.6, h: 0.4,
    fontSize: 17, fontFace: "Calibri", color: C.red, bold: true,
  });
  const c1p = [
    "\u6c42\u89e3\u5305\u542b\u6570\u767e\u6b21\u8bc4\u4f30 \u2192 \u8d77\u70b9\u5dee\u5219\u6d6a\u8d39\u4e25\u91cd",
    "\u751f\u6210 (get_float) \u76f4\u63a5\u9001\u5165\u6c42\u89e3 \u2192 \u65e0\u8d28\u91cf\u95e8\u63a7",
  ];
  c1p.forEach((txt, i) => {
    s3.addText([
      { text: "\u2022 ", options: { color: C.red, bold: true, fontSize: 14 } },
      { text: txt, options: { color: C.darkText, fontSize: 14 } },
    ], {
      x: 0.8, y: 1.75 + i * 0.5, w: 8.4, h: 0.4,
      fontFace: "Calibri", valign: "top",
    });
  });

  // Approach card
  s3.addShape(pres.shapes.RECTANGLE, {
    x: 0.5, y: 3.1, w: 9.0, h: 2.2,
    fill: { color: C.white }, shadow: makeShadow(),
  });
  s3.addText("\u6211\u4eec\u7684\u601d\u8def", {
    x: 0.7, y: 3.2, w: 8.6, h: 0.4,
    fontSize: 17, fontFace: "Calibri", color: C.accentDark, bold: true,
  });
  const c1a = [
    "\u751f\u6210\u79cd\u5b50 \u2192 \u8bc4\u4f30\u5bf9\u672a\u8986\u76d6\u5206\u652f\u7684\u8d28\u91cf \u2192 \u8bc4\u5206",
    "\u9009\u62e9\u6700\u9ad8\u8bc4\u5206\u79cd\u5b50\u4f5c\u4e3a\u6c42\u89e3\u8d77\u70b9",
    "\u751f\u6210\u9636\u6bb5\uff1a\u80fd\u5feb\u901f\u8986\u76d6\u7b80\u5355\u5206\u652f",
    "\u7cbe\u9009\u79cd\u5b50\u8fdb\u5165\u6c42\u89e3\uff1a\u66f4\u63a5\u8fd1\u8fb9\u754c \u2192 \u6210\u529f\u7387\u66f4\u9ad8",
  ];
  c1a.forEach((txt, i) => {
    s3.addText([
      { text: "\u2022 ", options: { color: C.mint, bold: true, fontSize: 14 } },
      { text: txt, options: { color: C.darkText, fontSize: 14 } },
    ], {
      x: 0.8, y: 3.75 + i * 0.4, w: 8.4, h: 0.35,
      fontFace: "Calibri", valign: "top",
    });
  });

  // ================================================================
  // P4 \u2014 C2: \u5360\u4f4d\u9875
  // ================================================================
  let s4 = pres.addSlide();
  s4.background = { color: C.cream };

  s4.addImage({ data: icons.random, x: 0.5, y: 0.25, w: 0.5, h: 0.5 });
  s4.addText("C2: \u5206\u7c7b\u8bed\u4e49\u503c + \u7ef4\u5ea6\u95f4\u5173\u8054", {
    x: 1.1, y: 0.25, w: 8.4, h: 0.55,
    fontSize: 28, fontFace: "Calibri", color: C.darkText, bold: true, valign: "middle",
  });

  s4.addShape(pres.shapes.RECTANGLE, {
    x: 2.0, y: 1.8, w: 6.0, h: 2.0,
    fill: { color: C.white }, rectRadius: 0.12, shadow: makeShadow(),
  });
  s4.addText("\u6309 IEEE 754 \u8bed\u4e49\u7c7b\u522b\u5bf9\u6d6e\u70b9\u503c\u5206\u7c7b\uff0c\u4e00\u7ec4\u8f93\u5165\u5185\u7ef4\u5ea6\u95f4\u4fdd\u7559\u5173\u8054", {
    x: 2.2, y: 1.9, w: 5.6, h: 1.0,
    fontSize: 16, fontFace: "Calibri", color: C.darkText, align: "center", lineSpacingMultiple: 1.3,
  });
  s4.addText("\uff08\u5f85\u8865\u5145\uff09", {
    x: 2.2, y: 3.0, w: 5.6, h: 0.6,
    fontSize: 14, fontFace: "Calibri", color: C.midText, align: "center",
  });

  // ================================================================
  // P5 \u2014 C3: \u76ee\u6807\u9a71\u52a8\u6c42\u89e3
  // ================================================================
  let s5 = pres.addSlide();
  s5.background = { color: C.cream };

  s5.addImage({ data: icons.crosshair, x: 0.5, y: 0.25, w: 0.5, h: 0.5 });
  s5.addText("C3: \u76ee\u6807\u9a71\u52a8\u6c42\u89e3", {
    x: 1.1, y: 0.25, w: 8.4, h: 0.55,
    fontSize: 28, fontFace: "Calibri", color: C.darkText, bold: true, valign: "middle",
  });

  // Problem \u2014 top half
  s5.addShape(pres.shapes.RECTANGLE, {
    x: 0.5, y: 1.1, w: 9.0, h: 1.9,
    fill: { color: C.white }, shadow: makeShadow(),
  });
  s5.addText("CoverMe \u7684\u95ee\u9898", {
    x: 0.7, y: 1.2, w: 8.6, h: 0.4,
    fontSize: 17, fontFace: "Calibri", color: C.red, bold: true,
  });
  s5.addText(
    "\u4f18\u5316\u5668\u6ca1\u6709\u56fa\u5b9a\u76ee\u6807\uff1a\u6bcf\u6b21\u8bc4\u4f30\u8fd4\u56de\u8def\u5f84\u4e0a\u6700\u540e\u4e00\u4e2a\u672a\u8986\u76d6\u5206\u652f\u3002\u76ee\u6807\u5206\u652f\u5728\u8bc4\u4f30\u95f4\u53ef\u80fd\u6f02\u79fb \u2192 \u4f18\u5316\u5668\u65e0\u6cd5\u5411\u5355\u4e2a\u7ea6\u675f\u6536\u655b\u3002",
    {
      x: 0.7, y: 1.7, w: 8.6, h: 1.1,
      fontSize: 14, fontFace: "Calibri", color: C.darkText, lineSpacingMultiple: 1.3,
    }
  );

  // Approach \u2014 bottom left
  s5.addShape(pres.shapes.RECTANGLE, {
    x: 0.5, y: 3.2, w: 4.5, h: 2.2,
    fill: { color: C.white }, shadow: makeShadow(),
  });
  s5.addText("\u6211\u4eec\u7684\u65b9\u6cd5", {
    x: 0.7, y: 3.3, w: 4.1, h: 0.4,
    fontSize: 17, fontFace: "Calibri", color: C.accentDark, bold: true,
  });
  s5.addText(
    "\u8fdb\u5165\u6c42\u89e3\u524d\u56fa\u5b9a\u4e00\u4e2a\u8986\u76d6\u76ee\u6807\uff08\u5355\u4e2a\u672a\u8986\u76d6\u53f6\u8282\u70b9\uff09\u3002\u6bcf\u6b21\u8bc4\u4f30\u7684\u8ddd\u79bb\u5ea6\u91cf\u6307\u5411\u540c\u4e00\u76ee\u6807 \u2192 \u4f18\u5316\u5668\u53ef\u6536\u655b\u3002",
    {
      x: 0.7, y: 3.8, w: 4.1, h: 1.4,
      fontSize: 14, fontFace: "Calibri", color: C.darkText, lineSpacingMultiple: 1.3,
    }
  );

  // Visual comparison \u2014 bottom right
  s5.addShape(pres.shapes.RECTANGLE, {
    x: 5.2, y: 3.2, w: 4.3, h: 2.2,
    fill: { color: C.darkPanel }, rectRadius: 0.1, shadow: makeShadow(),
  });
  s5.addText("\u65e0\u76ee\u6807\uff1a\u6f02\u79fb", {
    x: 5.4, y: 3.35, w: 3.9, h: 0.35,
    fontSize: 14, fontFace: "Calibri", color: C.red, bold: true,
  });
  s5.addShape(pres.shapes.LINE, {
    x: 5.8, y: 3.9, w: 3.0, h: 0,
    line: { color: C.red, width: 2, dashType: "dash" },
  });
  s5.addText("\u2190 \u2192 \u2190 \u6f02\u79fb", {
    x: 6.0, y: 4.05, w: 2.6, h: 0.35,
    fontSize: 12, fontFace: "Calibri", color: C.lightText, align: "center",
  });
  s5.addText("\u6709\u76ee\u6807\uff1a\u6536\u655b", {
    x: 5.4, y: 4.45, w: 3.9, h: 0.35,
    fontSize: 14, fontFace: "Calibri", color: C.mint, bold: true,
  });
  s5.addShape(pres.shapes.LINE, {
    x: 5.8, y: 5.0, w: 2.5, h: 0,
    line: { color: C.mint, width: 2 },
  });
  s5.addText("\u2192 \u76ee\u6807 \u2713", {
    x: 6.0, y: 5.05, w: 2.6, h: 0.35,
    fontSize: 12, fontFace: "Calibri", color: C.mint, align: "center", bold: true,
  });

  // ================================================================
  // P6 \u2014 C4: \u5206\u652f\u68ee\u6797\u4e0e\u5206\u53c9\u70b9\u8ddd\u79bb\u5ea6\u91cf
  // ================================================================
  let s6 = pres.addSlide();
  s6.background = { color: C.cream };

  s6.addImage({ data: icons.tree, x: 0.5, y: 0.25, w: 0.5, h: 0.5 });
  s6.addText("C4: \u5206\u652f\u68ee\u6797\u4e0e\u5206\u53c9\u70b9\u8ddd\u79bb\u5ea6\u91cf", {
    x: 1.1, y: 0.25, w: 8.4, h: 0.55,
    fontSize: 28, fontFace: "Calibri", color: C.darkText, bold: true, valign: "middle",
  });

  // Left: explanation
  s6.addShape(pres.shapes.RECTANGLE, {
    x: 0.5, y: 1.1, w: 4.8, h: 4.2,
    fill: { color: C.white }, shadow: makeShadow(),
  });
  s6.addText("\u5206\u652f\u5d4c\u5957\u5efa\u6a21\u4e3a\u68ee\u6797", {
    x: 0.7, y: 1.2, w: 4.4, h: 0.45,
    fontSize: 16, fontFace: "Calibri", color: C.accentDark, bold: true,
  });

  const forestPoints = [
    "\u6bcf\u4e2a\u8282\u70b9 = (\u6761\u4ef6, \u771f\u503c\u65b9\u5411)",
    "\u53f6\u8282\u70b9 = \u5206\u652f\u8986\u76d6\u76ee\u6807",
    "\u4e24\u4e2a\u8f93\u5165\u8def\u5f84\u7684\u5206\u53c9\u70b9\u5373 LCA",
    "\u8ddd\u79bb = (depth_diff, flip_distance)",
    "depth_diff = \u76ee\u6807\u6bd4\u5f53\u524d\u6df1\u5165\u7684\u5c42\u6570",
    "flip_distance = \u5728 LCA \u5904\u7ffb\u8f6c\u5206\u652f\u5224\u65ad\u6240\u9700\u7684\u503c\u5dee\u8ddd",
    "\u91cf\u5316\u4e86\u300c\u5f53\u524d\u8f93\u5165\u79bb\u8986\u76d6\u76ee\u6807\u8fd8\u5dee\u591a\u8fdc\u300d",
  ];
  forestPoints.forEach((txt, i) => {
    s6.addText(txt, {
      x: 0.75, y: 1.8 + i * 0.48, w: 4.3, h: 0.42,
      fontSize: 12.5, fontFace: "Calibri", color: C.darkText,
    });
  });

  // Right: Code-to-forest diagram
  s6.addShape(pres.shapes.RECTANGLE, {
    x: 5.5, y: 1.1, w: 4.0, h: 4.2,
    fill: { color: C.darkPanel }, rectRadius: 0.1, shadow: makeShadow(),
  });
  s6.addText("\u4ee3\u7801 \u2192 \u68ee\u6797", {
    x: 5.7, y: 1.2, w: 3.6, h: 0.4,
    fontSize: 16, fontFace: "Calibri", color: C.mint, bold: true, align: "center",
  });

  s6.addText(
    "if (x > 0.5) {\n  if (y < 1e-3)\n    return 1.0;\n  else return 2.0;\n} else return 0.0;",
    {
      x: 5.8, y: 1.65, w: 3.4, h: 0.9,
      fontSize: 11, fontFace: "Consolas", color: C.lightMint,
    }
  );

  s6.addText(
    "(x>0.5,T)\u2500\u2500(y<1e-3,T)\u2192L1\n         \u2514\u2500(y<1e-3,F)\u2192L2\n(x>0.5,F)\u2192L3",
    {
      x: 5.7, y: 2.7, w: 3.6, h: 1.0,
      fontSize: 11, fontFace: "Consolas", color: C.lightMint, align: "left",
    }
  );

  s6.addText("x=0.6, y=0.005\u2192L2\n\u76ee\u6807L1: LCA=(y<1e-3)\nflip=|0.005\u22120.001|=0.004", {
    x: 5.7, y: 3.85, w: 3.6, h: 1.2,
    fontSize: 11.5, fontFace: "Calibri", color: C.mint, bold: true,
  });

  // ================================================================
  // P7 \u2014 C5: ULP \u7ea7\u7cbe\u4fee \u2014 \u5360\u4f4d\u9875
  // ================================================================
  let s7 = pres.addSlide();
  s7.background = { color: C.cream };

  s7.addImage({ data: icons.microscope, x: 0.5, y: 0.25, w: 0.5, h: 0.5 });
  s7.addText("C5: ULP \u7ea7\u7cbe\u4fee", {
    x: 1.1, y: 0.25, w: 8.4, h: 0.55,
    fontSize: 28, fontFace: "Calibri", color: C.darkText, bold: true, valign: "middle",
  });

  s7.addShape(pres.shapes.RECTANGLE, {
    x: 2.0, y: 1.8, w: 6.0, h: 2.0,
    fill: { color: C.white }, rectRadius: 0.12, shadow: makeShadow(),
  });
  s7.addText("ULP \u7ea7\u7cbe\u4fee\uff1a\u5f53\u6c42\u89e3\u5668\u7cbe\u5ea6\u4e0d\u8db3\u4ee5\u8986\u76d6\u76ee\u6807\u5206\u652f\u65f6\uff0c\u901a\u8fc7\u9010\u4f4d\u5fae\u8c03\u7a81\u7834\u7cbe\u5ea6\u5c40\u9650", {
    x: 2.2, y: 1.9, w: 5.6, h: 1.0,
    fontSize: 15, fontFace: "Calibri", color: C.darkText, align: "center", lineSpacingMultiple: 1.3,
  });
  s7.addText("\uff08\u5f85\u8865\u5145\uff09", {
    x: 2.2, y: 3.0, w: 5.6, h: 0.6,
    fontSize: 14, fontFace: "Calibri", color: C.midText, align: "center",
  });

  // ================================================================
  // P8 \u2014 C6: \u81ea\u9002\u5e94\u751f\u6210/\u6c42\u89e3\u65f6\u95f4\u5206\u914d
  // ================================================================
  let s8 = pres.addSlide();
  s8.background = { color: C.cream };

  s8.addImage({ data: icons.balance, x: 0.5, y: 0.25, w: 0.5, h: 0.5 });
  s8.addText("C6: \u81ea\u9002\u5e94\u751f\u6210/\u6c42\u89e3\u65f6\u95f4\u5206\u914d", {
    x: 1.1, y: 0.25, w: 8.4, h: 0.55,
    fontSize: 28, fontFace: "Calibri", color: C.darkText, bold: true, valign: "middle",
  });

  // Top: explanation
  s8.addShape(pres.shapes.RECTANGLE, {
    x: 0.5, y: 1.1, w: 9.0, h: 1.6,
    fill: { color: C.white }, shadow: makeShadow(),
  });
  s8.addText("\u4e3a\u4ec0\u4e48\u9700\u8981\u81ea\u9002\u5e94\uff1f", {
    x: 0.7, y: 1.2, w: 8.6, h: 0.4,
    fontSize: 17, fontFace: "Calibri", color: C.accentDark, bold: true,
  });
  s8.addText("\u4e0d\u540c\u7a0b\u5e8f\u9700\u8981\u4e0d\u540c\u7684\u751f\u6210/\u6c42\u89e3\u6bd4\u4f8b\u3002\u56fa\u5b9a\u5206\u914d\u4e0d\u5168\u5c40\u6700\u4f18\uff1a\u6709\u7684\u7a0b\u5e8f\u9700\u8981\u66f4\u591a\u751f\u6210\u79cd\u5b50\uff0c\u6709\u7684\u9700\u8981\u66f4\u591a\u6c42\u89e3\u65f6\u95f4\u3002\u540c\u4e00\u7a0b\u5e8f\u5728\u4e0d\u540c\u8986\u76d6\u9636\u6bb5\u9700\u8981\u7684\u751f\u6210/\u6c42\u89e3\u6bd4\u4f8b\u4e5f\u53ef\u80fd\u4e0d\u540c\u3002", {
    x: 0.7, y: 1.6, w: 8.6, h: 0.9,
    fontSize: 14, fontFace: "Calibri", color: C.darkText, lineSpacingMultiple: 1.25,
  });

  // A/B mechanism \u2014 simplified
  s8.addText("A/B \u5b9e\u9a8c\u673a\u5236", {
    x: 0.7, y: 2.95, w: 4.3, h: 0.35,
    fontSize: 15, fontFace: "Calibri", color: C.accentDark, bold: true,
  });
  const abPoints = [
    "\u6bcf\u4e24\u8f6e\uff1a\u8fd0\u884c\u5f53\u524d\u65b9\u6848(A)\u4e0e\u5019\u9009\u65b9\u6848(B)",
    "\u82e5 B \u66f4\u4f18\u5219\u53d1\u5e03\u65b0\u65b9\u6848",
    "\u6b65\u957f\u81ea\u9002\u5e94\u8c03\u6574",
  ];
  abPoints.forEach((txt, i) => {
    s8.addText([
      { text: "\u2022 ", options: { color: C.accent, bold: true, fontSize: 13 } },
      { text: txt, options: { color: C.darkText, fontSize: 13 } },
    ], {
      x: 0.7, y: 3.35 + i * 0.45, w: 4.5, h: 0.4,
      fontFace: "Calibri",
    });
  });

  // Right chart area
  s8.addShape(pres.shapes.RECTANGLE, {
    x: 5.5, y: 2.85, w: 4.0, h: 2.45,
    fill: { color: C.darkPanel }, rectRadius: 0.1, shadow: makeShadow(),
  });
  s8.addText("\u751f\u6210/\u6c42\u89e3\u6bd4\u4f8b\u968f\u8f6e\u6b21\u53d8\u5316", {
    x: 5.7, y: 2.95, w: 3.6, h: 0.3,
    fontSize: 12, fontFace: "Calibri", color: C.mint, bold: true, align: "center",
  });

  // Legend clearly placed inside panel at top
  s8.addShape(pres.shapes.RECTANGLE, { x: 5.85, y: 3.35, w: 0.25, h: 0.2, fill: { color: C.mint } });
  s8.addText("\u751f\u6210", { x: 6.15, y: 3.3, w: 0.8, h: 0.3, fontSize: 10, fontFace: "Calibri", color: C.mint });
  s8.addShape(pres.shapes.RECTANGLE, { x: 7.1, y: 3.35, w: 0.25, h: 0.2, fill: { color: C.midBlue } });
  s8.addText("\u6c42\u89e3", { x: 7.4, y: 3.3, w: 0.8, h: 0.3, fontSize: 10, fontFace: "Calibri", color: C.midBlue });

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
    s8.addShape(pres.shapes.RECTANGLE, { x: bx, y: barBaseY - genH, w: barW, h: genH, fill: { color: C.mint } });
    s8.addShape(pres.shapes.RECTANGLE, { x: bx, y: barBaseY - genH - slvH, w: barW, h: slvH, fill: { color: C.midBlue } });
  });
  s8.addText("\u8f6e\u6b21 \u2192", { x: 5.8, y: 4.92, w: 3.5, h: 0.3, fontSize: 10, fontFace: "Calibri", color: C.lightText, align: "center" });

  // ================================================================
  // P9 \u2014 C7: \u8f6e\u6b21\uff08\u751f\u6210+\u6c42\u89e3\uff09\u5e76\u53d1\u67b6\u6784
  // ================================================================
  let s9 = pres.addSlide();
  s9.background = { color: C.cream };

  s9.addImage({ data: icons.server, x: 0.5, y: 0.25, w: 0.5, h: 0.5 });
  s9.addText("C7: \u8f6e\u6b21\uff08\u751f\u6210+\u6c42\u89e3\uff09\u5e76\u53d1\u67b6\u6784", {
    x: 1.1, y: 0.25, w: 8.4, h: 0.55,
    fontSize: 28, fontFace: "Calibri", color: C.darkText, bold: true, valign: "middle",
  });

  // Problem card
  s9.addShape(pres.shapes.RECTANGLE, {
    x: 0.5, y: 1.1, w: 4.3, h: 2.0,
    fill: { color: C.white }, shadow: makeShadow(),
  });
  s9.addText("\u6734\u7d20\u5e76\u53d1\u7684\u95ee\u9898", {
    x: 0.7, y: 1.2, w: 3.9, h: 0.4,
    fontSize: 15, fontFace: "Calibri", color: C.red, bold: true,
  });
  s9.addText(
    "\u6309\u4efb\u52a1\u89d2\u8272\u5206\u79bb\u8fdb\u7a0b\uff08\u751f\u6210\u8fdb\u7a0b vs \u6c42\u89e3\u8fdb\u7a0b\uff09\u2192 \u5171\u4eab\u4f18\u5148\u961f\u5217 \u2192 \u6bcf\u6b21\u751f\u6210\u8bc4\u4f30\u90fd\u5199\u5165\u961f\u5217 \u2192 \u9ad8\u9891\u6570\u636e\u7ade\u4e89\u3002",
    {
      x: 0.7, y: 1.65, w: 3.9, h: 1.2,
      fontSize: 13, fontFace: "Calibri", color: C.darkText, lineSpacingMultiple: 1.25,
    }
  );

  // Solution card
  s9.addShape(pres.shapes.RECTANGLE, {
    x: 5.2, y: 1.1, w: 4.3, h: 2.0,
    fill: { color: C.white }, shadow: makeShadow(),
  });
  s9.addText("\u6211\u4eec\u7684\u8bbe\u8ba1", {
    x: 5.4, y: 1.2, w: 3.9, h: 0.4,
    fontSize: 15, fontFace: "Calibri", color: C.accent, bold: true,
  });
  s9.addText(
    "\u6bcf\u4e2a\u8fdb\u7a0b\u6267\u884c\u5b8c\u6574\u8f6e\u6b21\uff08\u751f\u6210+\u6c42\u89e3\uff09\uff0c\u6309\u6bcf\u8f6e\u6b21\u5f00\u5934\u8bfb\u5230\u7684\u6700\u65b0\u5206\u914d\u65b9\u6848\u8fd0\u884c\u3002\u4ec5 P0 \u7ba1\u7406\u5206\u914d\u5b9e\u9a8c\u5e76\u53d1\u5e03\u65b9\u6848\u3002\u5171\u4eab\u72b6\u6001\u901a\u8fc7 rw-lock \u4fdd\u62a4\uff0c\u8bfb\u5199\u64cd\u4f5c\u6781\u5c11\u3002",
    {
      x: 5.4, y: 1.55, w: 3.9, h: 1.35,
      fontSize: 13, fontFace: "Calibri", color: C.darkText, lineSpacingMultiple: 1.2,
    }
  );

  // Architecture diagram
  s9.addShape(pres.shapes.RECTANGLE, {
    x: 0.5, y: 3.35, w: 9.0, h: 2.0,
    fill: { color: C.darkPanel }, rectRadius: 0.1, shadow: makeShadow(),
  });
  s9.addShape(pres.shapes.RECTANGLE, {
    x: 3.3, y: 3.55, w: 3.4, h: 0.6,
    fill: { color: C.mint }, rectRadius: 0.06,
  });
  s9.addText("P0: \u5206\u914d\u5b9e\u9a8c\u7ba1\u7406", {
    x: 3.3, y: 3.55, w: 3.4, h: 0.6,
    fontSize: 12, fontFace: "Calibri", color: C.darkPanel, bold: true, align: "center", valign: "middle",
  });
  s9.addShape(pres.shapes.RECTANGLE, {
    x: 2.8, y: 4.3, w: 4.4, h: 0.45,
    fill: { color: C.midBlue }, rectRadius: 0.04,
  });
  s9.addText("\u5171\u4eab\u72b6\u6001 (rw-lock): \u5168\u5c40\u8986\u76d6\u60c5\u51b5\u3001\u5206\u914d\u65b9\u6848\u7b49", {
    x: 2.8, y: 4.3, w: 4.4, h: 0.45,
    fontSize: 10.5, fontFace: "Calibri", color: C.white, align: "center", valign: "middle",
  });
  s9.addShape(pres.shapes.RECTANGLE, { x: 0.7, y: 4.95, w: 2.5, h: 0.35, fill: { color: C.accent }, rectRadius: 0.04 });
  s9.addText("Worker 1: \u5b8c\u6574\u8f6e\u6b21", { x: 0.7, y: 4.95, w: 2.5, h: 0.35, fontSize: 10.5, fontFace: "Calibri", color: C.white, align: "center", valign: "middle" });
  s9.addShape(pres.shapes.RECTANGLE, { x: 3.75, y: 4.95, w: 2.5, h: 0.35, fill: { color: C.accent }, rectRadius: 0.04 });
  s9.addText("Worker 2: \u5b8c\u6574\u8f6e\u6b21", { x: 3.75, y: 4.95, w: 2.5, h: 0.35, fontSize: 10.5, fontFace: "Calibri", color: C.white, align: "center", valign: "middle" });
  s9.addShape(pres.shapes.RECTANGLE, { x: 6.8, y: 4.95, w: 2.5, h: 0.35, fill: { color: C.accent }, rectRadius: 0.04 });
  s9.addText("Worker N: \u5b8c\u6574\u8f6e\u6b21", { x: 6.8, y: 4.95, w: 2.5, h: 0.35, fontSize: 10.5, fontFace: "Calibri", color: C.white, align: "center", valign: "middle" });

  // ================================================================
  // P10 \u2014 \u5360\u4f4d\u9875\uff1a\u5177\u4f53\u5b9e\u73b0 (dark)
  // ================================================================
  let s10 = pres.addSlide();
  s10.background = { color: C.darkBlue };

  s10.addShape(pres.shapes.RECTANGLE, {
    x: 2.0, y: 1.8, w: 6.0, h: 2.0,
    fill: { color: C.midBlue }, rectRadius: 0.12, shadow: makeShadow(),
  });
  s10.addText("\u5404\u8d21\u732e\u70b9\u7684\u5177\u4f53\u5b9e\u73b0", {
    x: 2.0, y: 1.8, w: 6.0, h: 1.2,
    fontSize: 32, fontFace: "Calibri", color: C.white, bold: true, align: "center", valign: "bottom",
  });
  s10.addText("\uff08\u5f85\u8865\u5145\uff09", {
    x: 2.0, y: 3.0, w: 6.0, h: 0.6,
    fontSize: 16, fontFace: "Calibri", color: C.lightMint, align: "center", valign: "top",
  });

  // ================================================================
  // P11 \u2014 \u5360\u4f4d\u9875\uff1a\u5b9e\u9a8c\u6548\u679c (light)
  // ================================================================
  let s11 = pres.addSlide();
  s11.background = { color: C.cream };

  s11.addShape(pres.shapes.RECTANGLE, {
    x: 2.0, y: 1.8, w: 6.0, h: 2.0,
    fill: { color: C.white }, rectRadius: 0.12, shadow: makeShadow(),
  });
  s11.addText("\u5b9e\u9a8c\u6548\u679c", {
    x: 2.0, y: 1.8, w: 6.0, h: 1.2,
    fontSize: 32, fontFace: "Calibri", color: C.darkText, bold: true, align: "center", valign: "bottom",
  });
  s11.addText("\uff08\u5f85\u8865\u5145\uff09", {
    x: 2.0, y: 3.0, w: 6.0, h: 0.6,
    fontSize: 16, fontFace: "Calibri", color: C.midText, align: "center", valign: "top",
  });

  // ================================================================
  // P12 \u2014 \u603b\u7ed3 (dark) \u2014 no core insight banner
  // ================================================================
  let s12 = pres.addSlide();
  s12.background = { color: C.darkBlue };

  s12.addText("\u603b\u7ed3", {
    x: 0.5, y: 0.3, w: 9.0, h: 0.65,
    fontSize: 32, fontFace: "Calibri", color: C.white, bold: true,
  });

  // Seven contributions \u2014 no core insight banner
  const contributions = [
    ["C1", "\u751f\u6210\u4e0e\u6c42\u89e3\u5206\u79bb + \u57fa\u4e8e\u8d28\u91cf\u8bc4\u4f30\u7684\u79cd\u5b50\u9009\u62e9"],
    ["C2", "\u5206\u7c7b\u8bed\u4e49\u503c + \u7ef4\u5ea6\u95f4\u5173\u8054"],
    ["C3", "\u76ee\u6807\u9a71\u52a8\u6c42\u89e3\uff1a\u56fa\u5b9a\u8986\u76d6\u76ee\u6807\u4f7f\u4f18\u5316\u5668\u6536\u655b"],
    ["C4", "\u5206\u652f\u68ee\u6797\u4e0e\u5206\u53c9\u70b9\u8ddd\u79bb\u5ea6\u91cf"],
    ["C5", "ULP \u7ea7\u7cbe\u4fee \u2014 \u6c42\u89e3\u5668\u7cbe\u5ea6\u76f2\u533a\u7684\u8986\u76d6\u624b\u6bb5"],
    ["C6", "\u81ea\u9002\u5e94\u751f\u6210/\u6c42\u89e3\u65f6\u95f4\u5206\u914d"],
    ["C7", "\u8f6e\u6b21\uff08\u751f\u6210+\u6c42\u89e3\uff09\u5e76\u53d1\u67b6\u6784\uff0c\u6d88\u9664\u9ad8\u9891\u5171\u4eab\u7ade\u4e89"],
  ];

  contributions.forEach((c, i) => {
    const cy = 1.2 + i * 0.55;
    s12.addShape(pres.shapes.RECTANGLE, {
      x: 0.5, y: cy, w: 0.65, h: 0.45,
      fill: { color: C.mint }, rectRadius: 0.04,
    });
    s12.addText(c[0], {
      x: 0.5, y: cy, w: 0.65, h: 0.45,
      fontSize: 14, fontFace: "Calibri", color: C.darkPanel, bold: true,
      align: "center", valign: "middle",
    });
    s12.addText(c[1], {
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