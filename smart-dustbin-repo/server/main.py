# main.py
import os
import asyncio
from fastapi import FastAPI, HTTPException
from pydantic import BaseModel
from twilio.rest import Client
from fastapi.middleware.cors import CORSMiddleware

class WhatsappMessage(BaseModel):
    message: str

app = FastAPI()

app.add_middleware(
    CORSMiddleware,
    allow_origins=["*"],        # Allow all origins
    allow_credentials=True,
    allow_methods=["*"],        # Allow all methods (GET, POST, etc.)
    allow_headers=["*"],        # Allow all headers
)

# Load secrets from environment variables — never hardcode credentials here.
# Set these in your shell or a .env file before running the server.
TWILIO_ACCOUNT_SID = os.getenv("TWILIO_ACCOUNT_SID")
TWILIO_AUTH_TOKEN = os.getenv("TWILIO_AUTH_TOKEN")
FROM_WHATSAPP = os.getenv("FROM_WHATSAPP", "whatsapp:+14155238886")
TO_WHATSAPP = os.getenv("TO_WHATSAPP", "whatsapp:+918446997322")

def send_whatsapp_message_blocking(message_text: str) -> str:
    """
    Blocking function that calls Twilio API to send a WhatsApp message.
    Returns the message SID.
    """
    client = Client(TWILIO_ACCOUNT_SID, TWILIO_AUTH_TOKEN)
    message = client.messages.create(
        from_=FROM_WHATSAPP,
        body=message_text,
        to=TO_WHATSAPP
    )
    # prints to server stdout for debugging
    print(message.sid)
    print(f"Sending WhatsApp message: {message_text}")
    return message.sid

@app.post("/whatsapp-message")
async def whatsapp_message(req: WhatsappMessage):
    # Validate
    if not req.message or not req.message.strip():
        raise HTTPException(status_code=400, detail="message required")

    # Run the blocking twilio client call in a thread so we don't block the event loop.
    sid = await asyncio.to_thread(send_whatsapp_message_blocking, req.message)
    return {"status": "Message sent", "sid": sid}

if __name__ == "__main__":
    import uvicorn
    uvicorn.run("main:app", host="0.0.0.0", port=8000, reload=True)