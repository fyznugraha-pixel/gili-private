import React, { createContext, useContext } from "react";

export interface StandaloneModuleFlyoutHostValue {
  standalone: boolean;
  moduleId: string;
  onClose: () => void;
}

const DEFAULT_HOST: StandaloneModuleFlyoutHostValue = {
  standalone: false,
  moduleId: "",
  onClose: () => {},
};

export const StandaloneModuleFlyoutContext =
  createContext<StandaloneModuleFlyoutHostValue>(DEFAULT_HOST);

export const useStandaloneModuleFlyout = (): StandaloneModuleFlyoutHostValue =>
  useContext(StandaloneModuleFlyoutContext);

export const StandaloneModuleFlyoutProvider: React.FC<{
  moduleId: string;
  onClose: () => void;
  children: React.ReactNode;
}> = ({ moduleId, onClose, children }) => {
  const value = React.useMemo<StandaloneModuleFlyoutHostValue>(
    () => ({ standalone: true, moduleId, onClose }),
    [moduleId, onClose]
  );
  return React.createElement(
    StandaloneModuleFlyoutContext.Provider,
    { value },
    children
  );
};
