void LiveAccount::accountAccess(const QString& action,const QString& first,const QString& second,
                               const QString& third,const QString& fourth)
{
    if(!foreground()||screenOff_||touchLocked_||remembered_.busy()||(!idle()&&!ready()))return;
    const auto input=first.trimmed().toUtf8();
    QByteArray frame;
    if((action=="ENROL"||action=="RECOVERY-EMAIL")&&mf::cloud::shareEmail(input.toStdString())){
        if(action=="RECOVERY-EMAIL")frame="RECOVERY-EMAIL "+input.toHex();
        else{
            auto password=second.toUtf8();
            const auto given=third.trimmed().toUtf8(), family=fourth.trimmed().toUtf8();
            if(valid(password,1024)&&password.size()>=8&&valid(given,128)&&valid(family,128))
                frame="ENROL "+input.toHex()+' '+password.toHex()+' '+given.toHex()+' '+family.toHex();
            wipe(password);
        }
    }else if(action=="ENROL-CONFIRM"||action=="RECOVERY-KEY"){
        const bool recovering=action=="RECOVERY-KEY";
        if(mf::accountAccess::link(input.toStdString(),recovering)){
            if(!recovering)frame="ENROL-CONFIRM "+input.toHex();
            else{
                auto key=second.trimmed().toLatin1(), password=third.toUtf8();
                if(key.endsWith("=="))key.chop(2);
                if(valid(password,1024)&&password.size()>=8&&mf::accountAccess::recoveryKey(key.toStdString()))
                    frame="RECOVERY-KEY "+input.toHex()+' '+key.toHex()+' '+password.toHex();
                wipe(key);wipe(password);
            }
        }
    }
    if(frame.isEmpty()){
        append(tr("Check the account details, MEGA email link, or recovery key and try again."));
        return;
    }
    frame+='\n';
    accessAction_=action;
    status_=tr("Contacting MEGA…");
    if(idle()){
        pendingLogin_.swap(frame);wipe(frame);
        arm();
        if(!process_){wipe(pendingLogin_);accessAction_.clear();}
    }else send(frame,AccountAccessReply,120000);
}

bool LiveAccount::handleAccountAccessReply(bool exited)
{
    if(expected_!=AccountAccessReply)return false;
    const QByteArray refused("ACCESS-REFUSED\n"), failed("ACCESS-FAILED\n");
    const QByteArray success=accessAction_=="ENROL"?"ENROL-SENT\n":accessAction_=="ENROL-CONFIRM"?"ENROL-CONFIRMED\n":
        accessAction_=="RECOVERY-EMAIL"?"RECOVERY-SENT\n":"RECOVERY-DONE\n";
    if(exited||output_==failed||(!success.startsWith(output_)&&!refused.startsWith(output_)&&!failed.startsWith(output_))){
        stop(tr("MEGA could not confirm the account operation. Check your email before retrying."));
        return true;
    }
    if(output_!=success&&output_!=refused)return true;
    const bool complete=output_==success;
    wipe(output_);deadline_.stop();expected_=None;
    const auto action=accessAction_;
    accessAction_.clear();
    if(!complete)append(tr("MEGA declined the request. Check the account details or use the recovery page in your browser."));
    else if(action=="ENROL"||action=="RECOVERY-EMAIL")append(tr("Check your email and paste the link MEGA sent you."));
    else append(tr("MEGA confirmed the change. Go back to sign in."));
    return true;
}
