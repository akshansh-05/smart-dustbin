// Code.gs - Google Apps Script for ESP32 ingestion + simple prediction

// ============ CONFIG ============
const SHEET_NAME = "Data";            // sheet tab name
const FULL_PERCENT = 80.0;            // percent considered "full"
const MAX_HISTORY_ROWS = 96;          // recent rows to check trend
const MIN_SLOPE = 0.0001;             // minimum slope
const API_KEY = "";                   // OPTIONAL

// ============ ENTRY POINTS ============
function doGet(e) {
  return ContentService
    .createTextOutput(JSON.stringify({status: "ok", message: "Dustbin API alive"}))
    .setMimeType(ContentService.MimeType.JSON);
}

function doPost(e) {
  try {
    // API key check (optional)
    if (API_KEY && (!e.parameter.key || e.parameter.key !== API_KEY)) {
      return jsonResponse({status: "error", message: "Invalid API key"});
    }

    // Parse payload
    let payload = {};
    if (e.postData && e.postData.type === "application/json") {
      payload = JSON.parse(e.postData.contents);
    } else if (e.postData && e.postData.type === "application/x-www-form-urlencoded") {
      payload = e.parameter;
    } else {
      try { payload = JSON.parse(e.postData.contents); }
      catch (_) { payload = e.parameter || {}; }
    }

    const now = new Date();
    const timestamp = payload.timestamp ? new Date(payload.timestamp) : now;

    let volume = safeNum(payload.volume) || safeNum(payload.filled_volume) || 0;
    let weight = safeNum(payload.weight) || safeNum(payload.weight_g) || 0;
    let fillPercent = safeNum(payload.fill) || safeNum(payload.fill_percent) || 0;
    let density = safeNum(payload.density) || safeNum(payload.density_g_cm3) || 0;
    let priority = safeNum(payload.priority) || 0;

    const ss = SpreadsheetApp.getActiveSpreadsheet();
    const sheet = ss.getSheetByName(SHEET_NAME) || ss.insertSheet(SHEET_NAME);

    ensureHeaderRow(sheet);

    const rawPayload = JSON.stringify(payload);

    const row = [
      timestamp,
      volume,
      weight,
      fillPercent,
      density,
      (density && density > 0) ? (density * 1000).toFixed(2) : "",
      priority,
      "",
      "",
      rawPayload
    ];

    sheet.appendRow(row);

    const predictedHours = computePrediction(sheet, FULL_PERCENT, MAX_HISTORY_ROWS);

    // Update last row column H
    const lastRow = sheet.getLastRow();
    sheet.getRange(lastRow, 8).setValue(predictedHours);

    return jsonResponse({
      status: "ok",
      message: "Data recorded",
      predictedHours: Number(predictedHours)
    });

  } catch (err) {
    return jsonResponse({status: "error", message: err.toString()});
  }
}

// ============ HELPERS ============
function jsonResponse(obj) {
  const output = ContentService.createTextOutput(JSON.stringify(obj));
  return output.setMimeType(ContentService.MimeType.JSON);
}

function safeNum(v) {
  if (v === undefined || v === null) return NaN;
  const n = Number(v);
  return isNaN(n) ? NaN : n;
}

function ensureHeaderRow(sheet) {
  const h = sheet.getRange(1,1,1,10).getValues()[0];
  if (h[0] !== "Timestamp") {
    sheet.getRange(1,1,1,10).setValues([[
      "Timestamp","Volume_cm3","Weight_g","FillPercent","Density_g_cm3",
      "Density_kg_m3","Priority","PredictedHours","Notes","RawPayload"
    ]]);
    sheet.setFrozenRows(1);
  }
}

// ============ PREDICTION ============
function computePrediction(sheet, fullPercent, maxRows) {
  const lastRow = sheet.getLastRow();
  if (lastRow <= 1) return 99999;

  const startRow = Math.max(2, lastRow - maxRows + 1);
  const numRows = lastRow - startRow + 1;

  const values = sheet.getRange(startRow, 1, numRows, 4).getValues();

  const xs = []; 
  const ys = [];

  for (let r of values) {
    const t = r[0];
    const f = Number(r[3]);
    if (!(t instanceof Date) || isNaN(f)) continue;
    xs.push(t.getTime() / (1000*3600));
    ys.push(f);
  }

  if (xs.length < 2) return 99999;

  const n = xs.length;
  const sumX = xs.reduce((a,b)=>a+b,0);
  const sumY = ys.reduce((a,b)=>a+b,0);
  const sumXY = xs.reduce((a,b,i)=>a + b*ys[i],0);
  const sumXX = xs.reduce((a,b)=>a + b*b,0);

  const denom = n*sumXX - sumX*sumX;
  if (Math.abs(denom) < 1e-12) return 99999;

  const m = (n*sumXY - sumX*sumY) / denom;
  const b = (sumY - m*sumX) / n;

  const currentFill = ys[ys.length - 1];

  if (m <= MIN_SLOPE) return 99999;

  const remaining = fullPercent - currentFill;
  if (remaining <= 0) return 0;

  const hours = remaining / m;
  if (!isFinite(hours) || hours < 0) return 99999;

  return Math.round(hours*100) / 100;
}