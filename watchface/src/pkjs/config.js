module.exports = [
  {
    "type": "heading",
    "defaultValue": "Line Dash"
  },
  {
    "type": "section",
    "items": [
      {
        "type": "heading",
        "defaultValue": "Hand"
      },
      {
        "type": "toggle",
        "messageKey": "HAND_STYLE",
        "label": "Full-length hand",
        "description": "On: the hand runs across the whole dial. Off: it ends in a fine needle tip past the hour marks.",
        "defaultValue": false
      },
      {
        "type": "color",
        "messageKey": "ACCENT_COLOR",
        "label": "Accent color",
        "description": "Color of the hand and the minute circle.",
        "defaultValue": "FF0000"
      }
    ]
  },
  {
    "type": "submit",
    "defaultValue": "Save"
  }
];
